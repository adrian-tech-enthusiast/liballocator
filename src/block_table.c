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
 * @file block_table.c
 * @brief A hash table from the address of a block to its record, with a lock for the threads. The
 *   counter that measures, the strict and the stress allocator find their blocks with it.
 */

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#ifndef __STDC_NO_THREADS__ // C11 lets a system leave its threads out.
#include <threads.h>
#endif
#include "../include/allocator_size.h"
#include "block_table.h"

#ifdef __STDC_NO_THREADS__

/**
 * Wait without giving a turn away, because this system has no function for that.
 */
static void let_others_work(void) {
}

#else

/**
 * Give the rest of this thread's turn to the others. The thread that has the lock may
 * be waiting for its turn, on one core or under Valgrind, and can't go on otherwise.
 */
static void let_others_work(void) {
  thrd_yield();
}

#endif

/**
 * The places of the smallest table. It is a power of 2, as every capacity.
 */
#define FIRST_CAPACITY 64

/**
 * At most one place in two is reserved. So a search is short, and always ends at
 * an empty place.
 */
#define PLACES_PER_BLOCK 2

/**
 * 2 to the power of 64, divided by the golden ratio: an odd number whose products
 * spread neighboring addresses over the whole table.
 */
#define HASH_FACTOR 0x9E3779B97F4A7C15U

/**
 * The upper half of the product, which every bit of the address changes.
 */
#define HASH_SHIFT 32

/**
 * Give the place where the search for a block starts.
 *
 * @param const struct allocator_block_table *table
 *   The table, which has places.
 * @param const void *block
 *   The address.
 *
 * @return size_t
 *   The index of the place.
 */
static size_t first_place(const struct allocator_block_table *table, const void *block) {
  uint64_t address = (uintptr_t)block;
  uint64_t product = address * HASH_FACTOR;
  return (size_t)(product >> HASH_SHIFT) & (table->capacity - 1);
}

/**
 * Give the place behind another one. The first place is behind the last one.
 *
 * @param const struct allocator_block_table *table
 *   The table.
 * @param size_t place
 *   The index of the place.
 *
 * @return size_t
 *   The index of the next one.
 */
static size_t next_place(const struct allocator_block_table *table, size_t place) {
  return (place + 1) & (table->capacity - 1);
}

/**
 * Tell how many steps forward lead from one place to another one.
 *
 * @param const struct allocator_block_table *table
 *   The table.
 * @param size_t from
 *   The index of the first place.
 * @param size_t to
 *   The index of the other one.
 *
 * @return size_t
 *   The number of steps.
 */
static size_t count_steps(const struct allocator_block_table *table, size_t from, size_t to) {
  return (to - from) & (table->capacity - 1);
}

/** {@inheritdoc} */
void allocator_internal_block_table_start(struct allocator_block_table *table) {
  table->records = NULL;
  table->capacity = 0;
  table->reserved_count = 0;
  atomic_flag_clear(&table->lock);
}

/** {@inheritdoc} */
void allocator_internal_block_table_lock(struct allocator_block_table *table) {
  bool is_taken = atomic_flag_test_and_set(&table->lock);
  while (is_taken) {
    let_others_work();
    is_taken = atomic_flag_test_and_set(&table->lock);
  }
}

/** {@inheritdoc} */
void allocator_internal_block_table_unlock(struct allocator_block_table *table) {
  atomic_flag_clear(&table->lock);
}

/**
 * Reserve a place when the table is large enough.
 *
 * @param struct allocator_block_table *table
 *   The table.
 *
 * @return size_t
 *   0 when the place is reserved; otherwise the capacity that the table needs.
 */
static size_t block_table_reserve_or_tell_capacity(struct allocator_block_table *table) {
  size_t wanted_capacity = 0;
  allocator_internal_block_table_lock(table);
  if (table->capacity == 0) {
    wanted_capacity = FIRST_CAPACITY;
  } else if (table->reserved_count == table->capacity / PLACES_PER_BLOCK) {
    wanted_capacity = allocator_size_multiply(table->capacity, 2);
  } else {
    table->reserved_count++;
  }
  allocator_internal_block_table_unlock(table);
  return wanted_capacity;
}

/**
 * Make an array of empty places.
 *
 * @param size_t capacity
 *   The number of places.
 * @param const struct allocator *source
 *   Where its memory comes from.
 *
 * @return struct allocator_block_record*
 *   The array, or NULL when there is no memory.
 */
static struct allocator_block_record* create_records(size_t capacity, const struct allocator *source) {
  size_t size = allocator_size_multiply(capacity, sizeof(struct allocator_block_record));
  if (size == SIZE_MAX) {
    return NULL;
  }
  struct allocator_block_record *records = source->allocate(size, source->context);
  if (records == NULL) {
    return NULL;
  }
  for (size_t i = 0; i < capacity; i++) {
    records[i].block = NULL;
  }
  return records;
}

/**
 * Move every record of a table into a larger array. The caller has the lock.
 *
 * @param struct allocator_block_table *table
 *   The table, which uses the larger array from now on.
 * @param struct allocator_block_record *records
 *   The larger array, with every place empty.
 * @param size_t capacity
 *   Its number of places.
 */
static void block_table_move_records(struct allocator_block_table *table, struct allocator_block_record *records, size_t capacity) {
  const struct allocator_block_record *old_records = table->records;
  size_t old_capacity = table->capacity;
  table->records = records;
  table->capacity = capacity;
  for (size_t i = 0; i < old_capacity; i++) {
    if (old_records[i].block != NULL) {
      allocator_internal_block_table_put(table, &old_records[i]);
    }
  }
}

/**
 * Let the table use a larger array, unless another thread was faster.
 *
 * @param struct allocator_block_table *table
 *   The table.
 * @param struct allocator_block_record *records
 *   The new array, with every place empty.
 * @param size_t capacity
 *   Its number of places.
 *
 * @return struct allocator_block_record*
 *   The array that nobody needs any more: the old one, or the new one; NULL when
 *   the table had none.
 */
static struct allocator_block_record* block_table_replace_records(struct allocator_block_table *table, struct allocator_block_record *records, size_t capacity) {
  struct allocator_block_record *unused_records = records;
  allocator_internal_block_table_lock(table);
  if (table->capacity < capacity) {
    unused_records = table->records;
    block_table_move_records(table, records, capacity);
  }
  allocator_internal_block_table_unlock(table);
  return unused_records;
}

/**
 * Give a table more places.
 *
 * @param struct allocator_block_table *table
 *   The table.
 * @param size_t capacity
 *   The number of places that it needs.
 * @param const struct allocator *source
 *   Where its memory comes from.
 *
 * @return enum allocator_status
 *   ALLOCATOR_OK when it has them; ALLOCATOR_NO_MEMORY when the source gives none.
 */
static enum allocator_status block_table_grow(struct allocator_block_table *table, size_t capacity, const struct allocator *source) {
  struct allocator_block_record *records = create_records(capacity, source);
  if (records == NULL) {
    return ALLOCATOR_NO_MEMORY;
  }
  struct allocator_block_record *unused_records = block_table_replace_records(table, records, capacity);
  if (unused_records != NULL) {
    source->release(unused_records, source->context);
  }
  return ALLOCATOR_OK;
}

/** {@inheritdoc} */
enum allocator_status allocator_internal_block_table_reserve(struct allocator_block_table *table, const struct allocator *source) {
  size_t wanted_capacity = block_table_reserve_or_tell_capacity(table);
  while (wanted_capacity != 0) {
    enum allocator_status status = block_table_grow(table, wanted_capacity, source);
    if (status != ALLOCATOR_OK) {
      return status;
    }

    // Other threads may have taken the new places, so it has to look again.
    wanted_capacity = block_table_reserve_or_tell_capacity(table);
  }
  return ALLOCATOR_OK;
}

/** {@inheritdoc} */
void allocator_internal_block_table_give_back(struct allocator_block_table *table, const struct allocator *source) {
  struct allocator_block_record *unused_records = NULL;
  allocator_internal_block_table_lock(table);
  table->reserved_count--;
  if (table->reserved_count == 0) {
    unused_records = table->records;
    table->records = NULL;
    table->capacity = 0;
  }
  allocator_internal_block_table_unlock(table);
  if (unused_records != NULL) {
    source->release(unused_records, source->context);
  }
}

/** {@inheritdoc} */
void* allocator_internal_block_table_get_block(struct allocator_block_table *table, const struct allocator *source, const struct allocator *owner, size_t size) {
  enum allocator_status status = allocator_internal_block_table_reserve(table, source);
  if (status != ALLOCATOR_OK) {
    return NULL;
  }
  void *block = owner->allocate(size, owner->context);
  if (block == NULL) {
    allocator_internal_block_table_give_back(table, source);
  }
  return block;
}

/** {@inheritdoc} */
void allocator_internal_block_table_put(struct allocator_block_table *table, const struct allocator_block_record *record) {
  size_t place = first_place(table, record->block);
  while (table->records[place].block != NULL) {
    place = next_place(table, place);
  }
  table->records[place] = *record;
}

/** {@inheritdoc} */
struct allocator_block_record* allocator_internal_block_table_find(const struct allocator_block_table *table, const void *block) {
  if (table->capacity == 0) {
    return NULL;
  }
  size_t place = first_place(table, block);
  while (table->records[place].block != NULL) {
    if (table->records[place].block == block) {
      return &table->records[place];
    }
    place = next_place(table, place);
  }
  return NULL;
}

/** {@inheritdoc} */
struct allocator_block_record allocator_internal_block_table_take(struct allocator_block_table *table, const struct allocator_block_record *found) {
  struct allocator_block_record record = *found;

  // A search stops at an empty place. So each record behind this one moves into
  // the gap, unless its own search starts behind the gap.
  size_t gap = (size_t)(found - table->records);
  size_t place = next_place(table, gap);
  while (table->records[place].block != NULL) {
    size_t start = first_place(table, table->records[place].block);
    size_t steps_from_start = count_steps(table, start, place);
    size_t steps_from_gap = count_steps(table, gap, place);
    if (steps_from_start >= steps_from_gap) {
      table->records[gap] = table->records[place];
      gap = place;
    }
    place = next_place(table, place);
  }
  table->records[gap].block = NULL;
  return record;
}

/** {@inheritdoc} */
struct allocator_block_record allocator_internal_block_table_remove(struct allocator_block_table *table, const void *block) {
  struct allocator_block_record record = {.block = NULL};
  allocator_internal_block_table_lock(table);
  const struct allocator_block_record *found = allocator_internal_block_table_find(table, block);
  if (found != NULL) {
    record = allocator_internal_block_table_take(table, found);
  }
  allocator_internal_block_table_unlock(table);
  return record;
}
