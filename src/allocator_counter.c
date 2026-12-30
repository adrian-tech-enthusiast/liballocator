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
 * @file allocator_counter.c
 * @brief An allocator that counts the requests and the blocks of a program, and refuses the
 *   requests that a test chooses. Its source gives the blocks, and allocator_counter_sizes.c
 *   measures them when the program wants that.
 */

#include <stdatomic.h>
#include <stdint.h>
#include "../include/allocator.h"
#include "../include/allocator_counter.h"
#include "../include/allocator_size.h"
#include "allocator_counter_sizes.h"
#include "block_table.h"
#include "complete_allocator.h"

/**
 * The counter of the program, which every file of it finds with allocator_counter_of_program().
 */
static struct allocator_counter program_counter;

/**
 * Count a call that asks for memory.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 *
 * @return size_t
 *   The number of the call, from 1.
 */
static size_t counter_count_call(struct allocator_counter *counter) {
  return atomic_fetch_add(&counter->call_count, 1) + 1;
}

/**
 * Tell whether a call has to fail: because of its number, or because of the size of
 * its block.
 *
 * @param const struct allocator_counter *counter
 *   The counter.
 * @param size_t call
 *   The number of the call.
 * @param size_t size
 *   The size of the block in bytes.
 *
 * @return int
 *   1 when it has to fail; otherwise 0.
 */
static int counter_has_to_refuse(const struct allocator_counter *counter, size_t call, size_t size) {
  size_t first_failure = atomic_load(&counter->first_failure);
  size_t last_failure = atomic_load(&counter->last_failure);
  size_t block_limit = atomic_load(&counter->block_limit);
  int is_chosen = call >= first_failure && call <= last_failure;
  return is_chosen != 0 || size > block_limit;
}

/**
 * Allocate a block, and measure it when the counter does that.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param size_t size
 *   The size in bytes.
 *
 * @return void*
 *   The source's block, or NULL.
 */
static void* counter_allocate(struct allocator_counter *counter, size_t size) {
  if (counter->is_measuring == 0) {
    return counter->source.allocate(size, counter->source.context);
  }
  return allocator_internal_counter_allocate_measured(counter, size);
}

/**
 * Allocate a block, and count it.
 *
 * @param size_t size
 *   The size in bytes.
 * @param void *context
 *   The counter.
 *
 * @return void*
 *   The source's block, or NULL.
 */
static void* allocate_and_count(size_t size, void *context) {
  struct allocator_counter *counter = context;
  size_t call = counter_count_call(counter);
  if (counter_has_to_refuse(counter, call, size)) {
    return NULL;
  }
  void *block = counter_allocate(counter, size);
  if (block != NULL) {
    atomic_fetch_add(&counter->block_count, 1);
  }
  return block;
}

/**
 * Give a block another size, and count the call. It stays one block.
 *
 * @param void *block
 *   The block.
 * @param size_t size
 *   The new size in bytes.
 * @param void *context
 *   The counter.
 *
 * @return void*
 *   The source's block, or NULL, and then the old one is as it was.
 */
static void* resize_and_count(void *block, size_t size, void *context) {
  struct allocator_counter *counter = context;
  size_t call = counter_count_call(counter);
  if (counter_has_to_refuse(counter, call, size)) {
    return NULL;
  }
  if (counter->is_measuring == 0) {
    return counter->source.resize(block, size, counter->source.context);
  }
  return allocator_internal_counter_resize_measured(counter, block, size);
}

/**
 * Free a block, and count it no more.
 *
 * @param void *block
 *   The block.
 * @param void *context
 *   The counter.
 */
static void free_and_count(void *block, void *context) {
  struct allocator_counter *counter = context;
  if (counter->is_measuring == 0) {
    counter->source.release(block, counter->source.context);
  } else {
    allocator_internal_counter_free_measured(counter, block);
  }
  atomic_fetch_sub(&counter->block_count, 1);
}

/**
 * Choose where the blocks of a counter come from.
 *
 * @param struct allocator_counter *counter
 *   The counter that has to start.
 * @param const struct allocator *source
 *   The source that the caller wants, or NULL for malloc().
 *
 * @return const struct allocator*
 *   The source. NULL when the counter can't start: it is NULL itself, the source lacks a
 *   function or is the counter, or malloc() isn't in this build.
 */
static const struct allocator* counter_choose_source(struct allocator_counter *counter, const struct allocator *source) {
  if (counter == NULL) {
    return NULL;
  }
  struct allocator own_functions = allocator_counter_functions(counter);
  return allocator_internal_source_or_default(source, &own_functions);
}

/** {@inheritdoc} */
int allocator_counter_start(struct allocator_counter *counter, const struct allocator *source) {
  const struct allocator *chosen_source = counter_choose_source(counter, source);
  if (chosen_source == NULL) {
    return 1;
  }
  counter->source = *chosen_source;
  atomic_init(&counter->block_count, 0);
  atomic_init(&counter->call_count, 0);
  atomic_init(&counter->first_failure, 0);
  atomic_init(&counter->last_failure, 0);
  atomic_init(&counter->block_limit, SIZE_MAX);
  counter->is_measuring = 0;
  allocator_internal_block_table_start(&counter->table);
  counter->total_limit = SIZE_MAX;
  counter->claimed_bytes = 0;
  atomic_init(&counter->bytes, 0);
  atomic_init(&counter->peak, 0);
  return 0;
}

/** {@inheritdoc} */
int allocator_counter_install(struct allocator_counter *counter) {
  const struct allocator *source = counter_choose_source(counter, NULL);
  if (source == NULL) {
    return 1;
  }

  // The choice comes first: a counter that is in use already keeps its counts then.
  struct allocator functions = allocator_counter_functions(counter);
  int status = allocator_set(&functions);
  if (status != 0) {
    return 1;
  }
  return allocator_counter_start(counter, source);
}

/** {@inheritdoc} */
struct allocator_counter* allocator_counter_of_program(void) {
  return &program_counter;
}

/** {@inheritdoc} */
int allocator_counter_start_measuring(struct allocator_counter *counter, const struct allocator *source) {
  int status = allocator_counter_start(counter, source);
  if (status == 0) {
    counter->is_measuring = 1;
  }
  return status;
}

/** {@inheritdoc} */
struct allocator allocator_counter_functions(struct allocator_counter *counter) {
  if (counter == NULL) {
    return allocator_internal_without_functions();
  }
  struct allocator functions = {.allocate = allocate_and_count, .resize = resize_and_count, .release = free_and_count, .context = counter};
  return functions;
}

/** {@inheritdoc} */
size_t allocator_counter_blocks(const struct allocator_counter *counter) {
  if (counter == NULL) {
    return SIZE_MAX;
  }
  return atomic_load(&counter->block_count);
}

/** {@inheritdoc} */
size_t allocator_counter_blocks_of_context(const void *context) {
  return allocator_counter_blocks(context);
}

/** {@inheritdoc} */
size_t allocator_counter_calls(const struct allocator_counter *counter) {
  if (counter == NULL) {
    return SIZE_MAX;
  }
  return atomic_load(&counter->call_count);
}

/** {@inheritdoc} */
void allocator_counter_limit_block(struct allocator_counter *counter, size_t size) {
  if (counter == NULL) {
    return;
  }
  atomic_store(&counter->block_limit, size);
}

/**
 * Give the number of a call that comes later.
 *
 * @param const struct allocator_counter *counter
 *   The counter.
 * @param size_t call_number
 *   Its number, counted from now on.
 *
 * @return size_t
 *   Its number since the start of the counter. SIZE_MAX, which no program reaches, when
 *   that doesn't fit, and for 0: no call has this number.
 */
static size_t counter_later_call(const struct allocator_counter *counter, size_t call_number) {
  if (call_number == 0) {
    return SIZE_MAX;
  }
  size_t call_count = atomic_load(&counter->call_count);
  return allocator_size_add(call_count, call_number);
}

/** {@inheritdoc} */
void allocator_counter_fail_once(struct allocator_counter *counter, size_t call_number) {
  if (counter == NULL) {
    return;
  }
  size_t call = counter_later_call(counter, call_number);
  atomic_store(&counter->first_failure, call);
  atomic_store(&counter->last_failure, call);
}

/** {@inheritdoc} */
void allocator_counter_fail_from(struct allocator_counter *counter, size_t call_number) {
  if (counter == NULL) {
    return;
  }
  size_t first_call = counter_later_call(counter, call_number);
  atomic_store(&counter->first_failure, first_call);
  atomic_store(&counter->last_failure, SIZE_MAX);
}

/** {@inheritdoc} */
void allocator_counter_fail_none(struct allocator_counter *counter) {
  if (counter == NULL) {
    return;
  }
  atomic_store(&counter->last_failure, 0);
}
