/*
  +----------------------------------------------------------------------+
  | Copyright 2026 Adrián Morelos                                        |
  +----------------------------------------------------------------------+
  | This source file is subject to the Apache License 2.0 that is        |
  | bundled with this package in the file LICENSE, and is available      |
  | through the World Wide Web at                                        |
  | <https://www.apache.org/licenses/LICENSE-2.0>.                       |
  |                                                                      |
  | SPDX-License-Identifier: Apache-2.0                                  |
  +----------------------------------------------------------------------+
  | Author: Adrián Morelos <https://github.com/adrian-tech-enthusiast>   |
  +----------------------------------------------------------------------+
*/

/**
 * @file allocator_counter_limits.c
 * @brief The sizes of the blocks that a counter measures: it writes each block down, adds the bytes
 *   up, and keeps the limit. allocator_counter.c hands its requests on to here.
 */

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include "../include/allocator_counter_limits.h"
#include "allocator_counter_measured.h"
#include "allocator_counter_started.h"
#include "block_table.h"

/**
 * Tell whether more bytes are within the limit. The caller has the lock.
 *
 * @param const struct allocator_counter *counter
 *   The counter.
 * @param size_t size
 *   The number of bytes.
 *
 * @return bool
 *   True when they are. A limit that was set later can be below the bytes that
 *   are claimed already.
 */
static bool counter_has_room(const struct allocator_counter *counter, size_t size) {
  if (counter->claimed_bytes > counter->total_limit) {
    return false;
  }
  return size <= counter->total_limit - counter->claimed_bytes;
}

/**
 * Claim bytes, when they are within the limit. They are claimed before the source is
 * asked, so two threads can't pass the limit together.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param size_t size
 *   The number of bytes.
 *
 * @return enum allocator_status
 *   ALLOCATOR_OK when they are claimed; ALLOCATOR_NO_MEMORY when they are above the limit.
 */
static enum allocator_status counter_claim(struct allocator_counter *counter, size_t size) {
  enum allocator_status status = ALLOCATOR_NO_MEMORY;
  allocator_internal_block_table_lock(&counter->table);
  if (counter_has_room(counter, size)) {
    counter->claimed_bytes += size;
    status = ALLOCATOR_OK;
  }
  allocator_internal_block_table_unlock(&counter->table);
  return status;
}

/**
 * Give claimed bytes up, because the source had none.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param size_t size
 *   The number of bytes.
 */
static void counter_give_up_claim(struct allocator_counter *counter, size_t size) {
  allocator_internal_block_table_lock(&counter->table);
  counter->claimed_bytes -= size;
  allocator_internal_block_table_unlock(&counter->table);
}

/**
 * Measure a block that has another size now. The bytes that it grows by were claimed
 * before. The caller has the lock.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param size_t old_size
 *   Its size until now in bytes; 0 for a new block.
 * @param size_t size
 *   Its new size; 0 for a block that is freed.
 */
static void counter_change_bytes(struct allocator_counter *counter, size_t old_size, size_t size) {
  size_t bytes = atomic_load(&counter->bytes) - old_size + size;
  atomic_store(&counter->bytes, bytes);
  if (bytes > atomic_load(&counter->peak)) {
    atomic_store(&counter->peak, bytes);
  }
  if (size < old_size) {
    counter->claimed_bytes -= old_size - size;
  }
}

/**
 * Write a new block down, and measure it.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param void *block
 *   The block. Its place in the table is reserved, and its bytes are claimed.
 * @param size_t size
 *   The size in bytes.
 */
static void counter_record_block(struct allocator_counter *counter, void *block, size_t size) {
  struct allocator_block_record record = {.block = block, .size = size};
  allocator_internal_block_table_lock(&counter->table);
  allocator_internal_block_table_put(&counter->table, &record);
  counter_change_bytes(counter, 0, size);
  allocator_internal_block_table_unlock(&counter->table);
}

/** {@inheritdoc} */
void* allocator_internal_counter_allocate_measured(struct allocator_counter *counter, size_t size) {
  enum allocator_status status = counter_claim(counter, size);
  if (status != ALLOCATOR_OK) {
    return NULL;
  }
  void *block = allocator_internal_block_table_get_block(&counter->table, &counter->source, &counter->source, size);
  if (block == NULL) {
    counter_give_up_claim(counter, size);
    return NULL;
  }
  counter_record_block(counter, block, size);
  return block;
}

/**
 * Let the source give a block another size, when the bytes that it grows by are within
 * the limit.
 *
 * @param struct allocator_counter *counter
 *   The counter, which measures.
 * @param const struct allocator_block_record *record
 *   The block.
 * @param size_t size
 *   The new size in bytes.
 *
 * @return void*
 *   The source's block, or NULL, and then the old one is as it was.
 */
static void* counter_resize_within_limit(struct allocator_counter *counter, const struct allocator_block_record *record, size_t size) {
  // A block that doesn't grow is never refused, also above the limit.
  if (size <= record->size) {
    return counter->source.resize(record->block, size, counter->source.context);
  }
  size_t added_size = size - record->size;
  enum allocator_status status = counter_claim(counter, added_size);
  if (status != ALLOCATOR_OK) {
    return NULL;
  }
  void *new_block = counter->source.resize(record->block, size, counter->source.context);
  if (new_block == NULL) {
    counter_give_up_claim(counter, added_size);
  }
  return new_block;
}

/**
 * Put a record back that was taken out for a resize, and measure the block.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param struct allocator_block_record *record
 *   The record.
 * @param void *new_block
 *   The block that the source gave, or NULL when the old one is as it was.
 * @param size_t size
 *   The size of the new block in bytes.
 */
static void counter_put_back(struct allocator_counter *counter, struct allocator_block_record *record, void *new_block, size_t size) {
  allocator_internal_block_table_lock(&counter->table);
  if (new_block != NULL) {
    counter_change_bytes(counter, record->size, size);
    record->block = new_block;
    record->size = size;
  }
  allocator_internal_block_table_put(&counter->table, record);
  allocator_internal_block_table_unlock(&counter->table);
}

/** {@inheritdoc} */
void* allocator_internal_counter_resize_measured(struct allocator_counter *counter, void *block, size_t size) {
  struct allocator_block_record record = allocator_internal_block_table_remove(&counter->table, block);
  if (record.block == NULL) {
    // The block isn't from this counter, so there is nothing to measure.
    return counter->source.resize(block, size, counter->source.context);
  }
  void *new_block = counter_resize_within_limit(counter, &record, size);
  counter_put_back(counter, &record, new_block, size);
  return new_block;
}

/** {@inheritdoc} */
void allocator_internal_counter_free_measured(struct allocator_counter *counter, void *block) {
  struct allocator_block_record record = allocator_internal_block_table_remove(&counter->table, block);

  // The source has the bytes back first. Only then may another thread use them.
  counter->source.release(block, counter->source.context);
  if (record.block == NULL) {
    return;
  }
  allocator_internal_block_table_lock(&counter->table);
  counter_change_bytes(counter, record.size, 0);
  allocator_internal_block_table_unlock(&counter->table);
  allocator_internal_block_table_give_back(&counter->table, &counter->source);
}

/** {@inheritdoc} */
enum allocator_status allocator_counter_start_measuring(struct allocator_counter *counter, const struct allocator *source) {
  enum allocator_status status = allocator_counter_start(counter, source);
  if (status == ALLOCATOR_OK) {
    counter->is_measuring = true;
  }
  return status;
}

/** {@inheritdoc} */
enum allocator_status allocator_counter_install_measuring(struct allocator_counter *counter) {
  enum allocator_status status = allocator_counter_install(counter);
  if (status == ALLOCATOR_OK) {
    counter->is_measuring = true;
  }
  return status;
}

/** {@inheritdoc} */
size_t allocator_counter_bytes(const struct allocator_counter *counter) {
  if (counter == NULL || !counter->is_measuring) {
    return SIZE_MAX;
  }
  return atomic_load(&counter->bytes);
}

/** {@inheritdoc} */
size_t allocator_counter_peak(const struct allocator_counter *counter) {
  if (counter == NULL || !counter->is_measuring) {
    return SIZE_MAX;
  }
  return atomic_load(&counter->peak);
}

/** {@inheritdoc} */
enum allocator_status allocator_counter_limit_total(struct allocator_counter *counter, size_t most_bytes) {
  if (counter == NULL || !counter->is_measuring || most_bytes == 0) {
    return ALLOCATOR_BAD_ARGUMENT;
  }
  allocator_internal_block_table_lock(&counter->table);
  counter->total_limit = most_bytes;
  allocator_internal_block_table_unlock(&counter->table);
  return ALLOCATOR_OK;
}

/** {@inheritdoc} */
enum allocator_status allocator_counter_limit_block(struct allocator_counter *counter, size_t most_bytes) {
  if (!allocator_internal_is_started_counter(counter) || most_bytes == 0) {
    return ALLOCATOR_BAD_ARGUMENT;
  }
  atomic_store(&counter->block_limit, most_bytes);
  return ALLOCATOR_OK;
}
