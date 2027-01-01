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
 * @file allocator_strict.c
 * @brief An allocator that finds mistakes: it takes the requests of the program, refuses a block
 *   that the program may not use, and moves a block at every resize. allocator_strict_marks.c looks
 *   at the blocks, and allocator_strict_kept_blocks.c keeps the freed ones.
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <num.h>
#include "../include/allocator.h"
#include "../include/allocator_strict.h"
#include "allocator_strict_end.h"
#include "allocator_strict_kept_blocks.h"
#include "allocator_strict_marks.h"
#include "block_table.h"
#include "chosen_source.h"
#include "complete_allocator.h"

/**
 * Give a request its number.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 *
 * @return size_t
 *   The number.
 */
static size_t count_request(struct allocator_strict *strict) {
  allocator_internal_block_table_lock(&strict->table);
  strict->request_count++;
  size_t request_number = strict->request_count;
  allocator_internal_block_table_unlock(&strict->table);
  return request_number;
}

/**
 * Get memory for a block and its two guards.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param size_t size
 *   The size of the block in bytes.
 *
 * @return unsigned char*
 *   The memory, which starts with the first guard; NULL when there is none.
 */
static unsigned char* get_whole_block(struct allocator_strict *strict, size_t size) {
  size_t whole_size = allocator_internal_strict_whole_size(size);
  if (whole_size == SIZE_MAX) {
    return NULL;
  }
  return allocator_internal_block_table_get_block(&strict->table, &strict->source, &strict->source, whole_size);
}

/**
 * Give a new block, filled, with its guards and its record.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param size_t size
 *   The size in bytes.
 * @param size_t request_number
 *   The number of the request.
 *
 * @return void*
 *   The block, or NULL.
 */
static void* give_block(struct allocator_strict *strict, size_t size, size_t request_number) {
  unsigned char *whole_block = get_whole_block(strict, size);
  if (whole_block == NULL) {
    return NULL;
  }
  unsigned char *block = allocator_internal_strict_fill_new(whole_block, size);
  struct allocator_block_record record = {.block = block, .size = size, .request_number = request_number};
  allocator_internal_block_table_lock(&strict->table);
  allocator_internal_block_table_put(&strict->table, &record);
  allocator_internal_block_table_unlock(&strict->table);
  return block;
}

/**
 * Read what is known of a block that the program hands in. The caller has the lock.
 *
 * @param const struct allocator_strict *strict
 *   The strict allocator.
 * @param void *block
 *   The address.
 * @param struct allocator_block_record *record_out
 *   Receives it. For an unknown block, it has only the address.
 *
 * @return enum allocator_mistake
 *   Why the program may not use the block; ALLOCATOR_NO_MISTAKE when it may.
 */
static enum allocator_mistake read_record(const struct allocator_strict *strict, void *block, struct allocator_block_record *record_out) {
  const struct allocator_block_record *found = allocator_internal_block_table_find(&strict->table, block);
  if (found == NULL) {
    *record_out = (struct allocator_block_record){.block = block};
    return ALLOCATOR_UNKNOWN_BLOCK;
  }
  *record_out = *found;
  return found->is_freed ? ALLOCATOR_USED_AFTER_FREE : ALLOCATOR_NO_MISTAKE;
}

/**
 * Accept a block that the program may use, and tell why it may not use another one.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param enum allocator_mistake mistake
 *   The mistake, or ALLOCATOR_NO_MISTAKE.
 * @param const struct allocator_block_record *record
 *   The block.
 *
 * @return bool
 *   True when the program may use it.
 */
static bool accept_block(struct allocator_strict *strict, enum allocator_mistake mistake, const struct allocator_block_record *record) {
  if (mistake == ALLOCATOR_NO_MISTAKE) {
    return true;
  }
  allocator_internal_strict_tell(strict, mistake, record);
  return false;
}

/**
 * Look a block up that the program wants to resize.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param void *block
 *   The address.
 * @param struct allocator_block_record *record_out
 *   Receives what is known of the block.
 *
 * @return bool
 *   True when the block is in use. Otherwise the program was told.
 */
static bool look_up_block(struct allocator_strict *strict, void *block, struct allocator_block_record *record_out) {
  allocator_internal_block_table_lock(&strict->table);
  enum allocator_mistake mistake = read_record(strict, block, record_out);
  allocator_internal_block_table_unlock(&strict->table);
  return accept_block(strict, mistake, record_out);
}

/**
 * Look a block up that the program frees. It counts as freed from now on, also for
 * another thread.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param void *block
 *   The address.
 * @param struct allocator_block_record *record_out
 *   Receives what is known of the block, as it was before.
 *
 * @return bool
 *   True when the block was in use. Otherwise the program was told.
 */
static bool mark_freed(struct allocator_strict *strict, void *block, struct allocator_block_record *record_out) {
  allocator_internal_block_table_lock(&strict->table);
  enum allocator_mistake mistake = read_record(strict, block, record_out);
  if (mistake == ALLOCATOR_NO_MISTAKE) {
    struct allocator_block_record *found = allocator_internal_block_table_find(&strict->table, block);
    found->is_freed = true;
  }
  allocator_internal_block_table_unlock(&strict->table);
  return accept_block(strict, mistake, record_out);
}

/**
 * Free a block: look at its guards, fill it, and keep it back.
 *
 * @param void *block
 *   The block.
 * @param void *context
 *   The strict allocator.
 */
static void free_strictly(void *block, void *context) {
  struct allocator_strict *strict = context;
  struct allocator_block_record record;
  bool was_in_use = mark_freed(strict, block, &record);
  if (!was_in_use) {
    return;
  }
  allocator_internal_strict_check_block(strict, &record);
  allocator_internal_strict_fill_freed(block, record.size);
  allocator_internal_strict_keep_back(strict, &record);
  allocator_internal_strict_give_back_above(strict, strict->kept_size);
}

/**
 * Allocate a block that holds no sensible value.
 *
 * @param size_t size
 *   The size in bytes.
 * @param void *context
 *   The strict allocator.
 *
 * @return void*
 *   The block, or NULL.
 */
static void* allocate_strictly(size_t size, void *context) {
  struct allocator_strict *strict = context;
  size_t request_number = count_request(strict);
  return give_block(strict, size, request_number);
}

/**
 * Give a block another size, always at another address.
 *
 * @param void *block
 *   The block.
 * @param size_t size
 *   The new size in bytes.
 * @param void *context
 *   The strict allocator.
 *
 * @return void*
 *   The new block, or NULL, and then the old one is as it was.
 */
static void* resize_strictly(void *block, size_t size, void *context) {
  struct allocator_strict *strict = context;
  size_t request_number = count_request(strict);
  struct allocator_block_record record;
  bool is_in_use = look_up_block(strict, block, &record);
  if (!is_in_use) {
    return NULL;
  }
  void *new_block = give_block(strict, size, request_number);
  if (new_block == NULL) {
    return NULL;
  }
  size_t copied_size = num_smaller_size(record.size, size);
  memcpy(new_block, block, copied_size);
  free_strictly(block, strict);
  return new_block;
}

/**
 * Tell whether there is a strict allocator that was started.
 *
 * @param const struct allocator_strict *strict
 *   The strict allocator, or NULL.
 *
 * @return bool
 *   True when it has a source, which its start gives it.
 */
static bool is_started_strict(const struct allocator_strict *strict) {
  return strict != NULL && allocator_internal_is_complete(&strict->source);
}

/**
 * Put the functions of a strict allocator together. It doesn't have to be started.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 *
 * @return struct allocator
 *   The allocator.
 */
static struct allocator make_strict_functions(struct allocator_strict *strict) {
  struct allocator functions = {.allocate = allocate_strictly, .resize = resize_strictly, .release = free_strictly, .context = strict};
  return functions;
}

/**
 * Choose where the blocks of a strict allocator come from.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator that has to start.
 * @param const struct allocator *source
 *   The source that the caller wants, or NULL for malloc().
 *
 * @return const struct allocator*
 *   The source. NULL when the strict allocator can't start: it is NULL itself, the source
 *   lacks a function or is this allocator, or malloc() isn't in this build.
 */
static const struct allocator* choose_strict_source(struct allocator_strict *strict, const struct allocator *source) {
  if (strict == NULL) {
    return NULL;
  }
  struct allocator own_functions = make_strict_functions(strict);
  return allocator_internal_source_or_default(source, &own_functions);
}

/** {@inheritdoc} */
enum allocator_status allocator_strict_start(struct allocator_strict *strict, size_t kept_size, const struct allocator *source) {
  const struct allocator *chosen_source = choose_strict_source(strict, source);
  if (chosen_source == NULL) {
    return ALLOCATOR_BAD_ARGUMENT;
  }
  strict->source = *chosen_source;
  strict->report = NULL;
  strict->context = NULL;
  allocator_internal_block_table_start(&strict->table);
  strict->kept_size = kept_size;
  strict->kept_bytes = 0;
  strict->first_freed = NULL;
  strict->last_freed = NULL;
  strict->request_count = 0;
  strict->mistake_count = 0;
  return ALLOCATOR_OK;
}

/** {@inheritdoc} */
enum allocator_status allocator_strict_install(struct allocator_strict *strict, size_t kept_size) {
  const struct allocator *source = choose_strict_source(strict, NULL);
  if (source == NULL) {
    return ALLOCATOR_BAD_ARGUMENT;
  }

  // The choice comes first: a strict allocator that is in use already keeps its table then.
  struct allocator functions = make_strict_functions(strict);
  enum allocator_status status = allocator_set(&functions);
  if (status != ALLOCATOR_OK) {
    return status;
  }
  return allocator_strict_start(strict, kept_size, source);
}

/** {@inheritdoc} */
void allocator_strict_set_report(struct allocator_strict *strict, allocator_report_function report, void *context) {
  if (!is_started_strict(strict)) {
    return;
  }
  strict->report = report;
  strict->context = context;
}

/** {@inheritdoc} */
struct allocator allocator_strict_functions(struct allocator_strict *strict) {
  if (!is_started_strict(strict)) {
    return allocator_internal_without_functions();
  }
  return make_strict_functions(strict);
}

/**
 * Look at every block that is in the table. Each mistake is told and counted.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator, which is started.
 */
static void check_all_blocks(struct allocator_strict *strict) {
  for (size_t i = 0; i < strict->table.capacity; i++) {
    const struct allocator_block_record *record = &strict->table.records[i];
    if (record->block != NULL) {
      allocator_internal_strict_check_block(strict, record);
    }
  }
}

/** {@inheritdoc} */
size_t allocator_strict_check(struct allocator_strict *strict) {
  if (!is_started_strict(strict)) {
    return SIZE_MAX;
  }
  check_all_blocks(strict);
  return strict->mistake_count;
}

/**
 * Tell every block that is in the table, unless an earlier call told it.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator, which keeps no freed block back any more.
 */
static void tell_left_blocks(struct allocator_strict *strict) {
  for (size_t i = 0; i < strict->table.capacity; i++) {
    struct allocator_block_record *record = &strict->table.records[i];
    if (record->block != NULL && !record->is_told) {
      record->is_told = true;
      allocator_internal_strict_tell(strict, ALLOCATOR_BLOCK_LEFT, record);
    }
  }
}

/** {@inheritdoc} */
void allocator_internal_strict_end(struct allocator_strict *strict) {
  check_all_blocks(strict);
  allocator_internal_strict_give_back_above(strict, 0);
  tell_left_blocks(strict);
}

/** {@inheritdoc} */
size_t allocator_strict_finish(struct allocator_strict *strict) {
  if (!is_started_strict(strict)) {
    return SIZE_MAX;
  }
  allocator_internal_strict_end(strict);
  return strict->mistake_count;
}
