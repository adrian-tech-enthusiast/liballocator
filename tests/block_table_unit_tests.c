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
 * @file block_table_unit_tests.c
 * @brief The tests of the table that knows the size of each block.
 */

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <threads.h>
#include <prng.h>
#include <test.h>
#include "../include/allocator_counter.h"
#include "../include/allocator_counter_failures.h"
#include "../src/block_table.h"
#include "block_table_unit_tests.h"
#include "chosen_allocator.h"

/**
 * The most blocks of a random run, and the bytes between two addresses.
 */
#define MOST_BLOCKS 2000
#define ADDRESS_DISTANCE 16

/**
 * What gives the addresses. Nothing is read or written there.
 */
static unsigned char addresses[MOST_BLOCKS * ADDRESS_DISTANCE];

/**
 * The size of each block that is in the table, or 0. The table is compared with
 * this list.
 */
static size_t expected_sizes[MOST_BLOCKS];

/**
 * A table whose memory comes through a counter.
 */
struct counted_table {

  /**
   * The counter.
   *
   * @var struct allocator_counter counter.
   */
  struct allocator_counter counter;

  /**
   * The counter as an allocator.
   *
   * @var struct allocator source.
   */
  struct allocator source;

  /**
   * The table.
   *
   * @var struct allocator_block_table table.
   */
  struct allocator_block_table table;
};

/**
 * A table that a thread waits for.
 */
struct locked_table {

  /**
   * The table.
   *
   * @var struct allocator_block_table table.
   */
  struct allocator_block_table table;

  /**
   * 1 as soon as the thread is about to take the lock.
   *
   * @var atomic_bool is_waiting.
   */
  atomic_bool is_waiting;

  /**
   * 1 as soon as the thread has the lock.
   *
   * @var atomic_bool is_done.
   */
  atomic_bool is_done;
};

/**
 * A source that lets another thread be faster: before it gives its first block, it
 * reserves places in the same table. A table never resizes a block.
 */
struct slow_source {

  /**
   * The table.
   *
   * @var struct allocator_block_table *table.
   */
  struct allocator_block_table *table;

  /**
   * Where the blocks come from.
   *
   * @var struct allocator source.
   */
  struct allocator source;

  /**
   * How many places the other thread reserves.
   *
   * @var size_t place_count.
   */
  size_t place_count;
};

/**
 * Start a table without a block, and the list with none.
 *
 * @param struct counted_table *counted
 *   Gets the table and its counter.
 *
 * @return bool
 *   True when the counter started.
 */
static bool start_counted_table(struct counted_table *counted) {
  allocator_internal_block_table_start(&counted->table);
  memset(expected_sizes, 0, sizeof(expected_sizes));
  return start_plain_counter(&counted->counter, &counted->source);
}

/**
 * Compare what the table has of a block with the list.
 *
 * @param const struct allocator_block_table *table
 *   The table.
 * @param size_t index
 *   The index of the block.
 *
 * @return size_t
 *   0 when it is right; otherwise 1.
 */
static size_t compare_block(const struct allocator_block_table *table, size_t index) {
  const void *block = addresses + index * ADDRESS_DISTANCE;
  const struct allocator_block_record *record = allocator_internal_block_table_find(table, block);
  if (record == NULL) {
    return expected_sizes[index] != 0;
  }
  return record->block != block || record->size != expected_sizes[index];
}

/**
 * Put a block into the table that isn't there.
 *
 * @param struct counted_table *counted
 *   The table.
 * @param size_t index
 *   The index of the block.
 * @param size_t size
 *   Its size, not 0.
 *
 * @return size_t
 *   0 when it is there; 1 when there was no place for it.
 */
static size_t add_block(struct counted_table *counted, size_t index, size_t size) {
  enum allocator_status status = allocator_internal_block_table_reserve(&counted->table, &counted->source);
  if (status != ALLOCATOR_OK) {
    return 1;
  }
  struct allocator_block_record record = {.block = addresses + index * ADDRESS_DISTANCE, .size = size};
  allocator_internal_block_table_put(&counted->table, &record);
  expected_sizes[index] = size;
  return 0;
}

/**
 * Take a block out of the table.
 *
 * @param struct counted_table *counted
 *   The table.
 * @param size_t index
 *   The index of the block, which has to be there.
 *
 * @return size_t
 *   0 when the table had it with its size; otherwise 1.
 */
static size_t remove_block(struct counted_table *counted, size_t index) {
  const void *block = addresses + index * ADDRESS_DISTANCE;
  const struct allocator_block_record *found = allocator_internal_block_table_find(&counted->table, block);
  if (found == NULL) {
    return 1;
  }
  struct allocator_block_record record = allocator_internal_block_table_take(&counted->table, found);
  allocator_internal_block_table_give_back(&counted->table, &counted->source);
  bool is_right = record.block == block && record.size == expected_sizes[index];
  expected_sizes[index] = 0;
  return is_right ? 0 : 1;
}

/**
 * Put blocks in and take them out by chance, and compare two of them after each step.
 *
 * @param struct counted_table *counted
 *   The table.
 * @param size_t block_count
 *   How many different blocks there are.
 * @param size_t step_count
 *   How many times to change one.
 *
 * @return size_t
 *   The number of wrong answers.
 */
static size_t change_random_blocks(struct counted_table *counted, size_t block_count, size_t step_count) {
  struct prng *prng = prng_create(10);
  if (prng == NULL) {
    return 1;
  }
  size_t wrong_count = 0;
  for (size_t step = 1; step <= step_count; step++) {
    size_t index = (size_t)prng_next_below(prng, block_count);
    size_t other_index = (size_t)prng_next_below(prng, block_count);
    if (expected_sizes[index] == 0) {
      wrong_count += add_block(counted, index, step);
    } else {
      wrong_count += remove_block(counted, index);
    }
    wrong_count += compare_block(&counted->table, index);
    wrong_count += compare_block(&counted->table, other_index);
  }
  prng_destroy(prng);
  return wrong_count;
}

/**
 * Compare every block, and take out those that are in the table.
 *
 * @param struct counted_table *counted
 *   The table.
 * @param size_t block_count
 *   How many different blocks there are.
 *
 * @return size_t
 *   The number of wrong answers.
 */
static size_t remove_every_block(struct counted_table *counted, size_t block_count) {
  size_t wrong_count = 0;
  for (size_t i = 0; i < block_count; i++) {
    wrong_count += compare_block(&counted->table, i);
    if (expected_sizes[i] != 0) {
      wrong_count += remove_block(counted, i);
    }
  }
  return wrong_count;
}

/**
 * Compare the table with a list, while blocks come and go by chance.
 *
 * @param size_t block_count
 *   How many different blocks there are, at most MOST_BLOCKS.
 * @param size_t step_count
 *   How many times to change one.
 * @param const char *name
 *   What is tested.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_random_blocks(size_t block_count, size_t step_count, const char *name) {
  struct counted_table counted;
  bool is_started = start_counted_table(&counted);
  size_t wrong_count = change_random_blocks(&counted, block_count, step_count);
  wrong_count += remove_every_block(&counted, block_count);
  size_t left_count = allocator_counter_blocks(&counted.counter);
  int failure_count = unit_test_report("the table and a list have the same blocks", is_started && wrong_count == 0, name);
  failure_count += unit_test_report("without a block, the table needs no memory", left_count == 0 && counted.table.capacity == 0, name);
  return failure_count;
}

/**
 * Reserve the first place without memory for a table.
 *
 * @return int
 *   0 when the test passed; otherwise 1.
 */
static int test_no_first_table(void) {
  struct counted_table counted;
  bool is_started = start_counted_table(&counted);
  allocator_counter_fail_once(&counted.counter, 1);
  enum allocator_status status = allocator_internal_block_table_reserve(&counted.table, &counted.source);
  return unit_test_report("no memory for the first table", is_started && status == ALLOCATOR_NO_MEMORY, "it is refused");
}

/**
 * Put blocks into a table until it would have to grow, without memory for that.
 *
 * @param struct counted_table *counted
 *   The table, without a block.
 *
 * @return size_t
 *   How many blocks it took.
 */
static size_t fill_table(struct counted_table *counted) {
  // The first one takes memory, and it is enough for some more.
  size_t refused_count = add_block(counted, 0, 1);
  allocator_counter_fail_from(&counted->counter, 1);
  size_t block_count = 0;
  while (refused_count == 0 && block_count + 1 < MOST_BLOCKS) {
    block_count++;
    refused_count += add_block(counted, block_count, block_count + 1);
  }
  return block_count;
}

/**
 * Use a table that can't grow: take a record out and put it back.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_full_table(void) {
  struct counted_table counted;
  bool is_started = start_counted_table(&counted);
  size_t block_count = fill_table(&counted);
  int failure_count = unit_test_report("no memory for a larger table", is_started && block_count == counted.table.capacity / 2, "half of the places can be used");
  const struct allocator_block_record *found = allocator_internal_block_table_find(&counted.table, addresses);
  if (found == NULL) {
    return failure_count + unit_test_report("no memory for a larger table", 0, "the first record is there");
  }
  struct allocator_block_record record = allocator_internal_block_table_take(&counted.table, found);
  allocator_internal_block_table_put(&counted.table, &record);
  size_t wrong_count = remove_every_block(&counted, block_count);
  size_t left_count = allocator_counter_blocks(&counted.counter);
  failure_count += unit_test_report("no memory for a larger table", wrong_count == 0, "a record that was taken out can go back, and the others are still there");
  failure_count += unit_test_report("no memory for a larger table", left_count == 0, "nothing is left");
  return failure_count;
}

/**
 * Reserve places for another thread, then give a block.
 *
 * @param size_t size
 *   The size in bytes.
 * @param void *context
 *   The struct slow_source.
 *
 * @return void*
 *   The block, or NULL.
 */
static void* allocate_slowly(size_t size, void *context) {
  struct slow_source *slow = context;
  size_t place_count = slow->place_count;
  slow->place_count = 0;
  for (size_t i = 0; i < place_count; i++) {
    enum allocator_status status = allocator_internal_block_table_reserve(slow->table, &slow->source);
    if (status != ALLOCATOR_OK) {
      return NULL;
    }
  }
  return slow->source.allocate(size, slow->source.context);
}

/**
 * Free a block of the slow source.
 *
 * @param void *block
 *   The block.
 * @param void *context
 *   The struct slow_source.
 */
static void free_slowly(void *block, void *context) {
  struct slow_source *slow = context;
  slow->source.release(block, slow->source.context);
}

/**
 * Let another thread make the table larger while one asks for the memory to do
 * the same.
 *
 * @param size_t place_count
 *   How many places the other thread reserves.
 * @param const char *name
 *   What is tested.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_faster_thread(size_t place_count, const char *name) {
  struct counted_table counted;
  bool is_started = start_counted_table(&counted);
  struct slow_source slow = {&counted.table, counted.source, place_count};
  struct allocator source = {allocate_slowly, NULL, free_slowly, &slow};
  enum allocator_status status = allocator_internal_block_table_reserve(&counted.table, &source);
  size_t block_count = allocator_counter_blocks(&counted.counter);
  size_t reserved_count = counted.table.reserved_count;
  int failure_count = unit_test_report("another thread is faster", is_started && status == ALLOCATOR_OK, name);
  failure_count += unit_test_report("another thread is faster, and all have their place", reserved_count == (size_t)place_count + 1, name);
  failure_count += unit_test_report("another thread is faster, and half of the table is free", counted.table.capacity / 2 >= reserved_count, name);
  failure_count += unit_test_report("another thread is faster, and one array is left", block_count == 1, name);
  for (size_t i = 0; i < reserved_count; i++) {
    allocator_internal_block_table_give_back(&counted.table, &source);
  }
  block_count = allocator_counter_blocks(&counted.counter);
  failure_count += unit_test_report("another thread is faster, and none is left at the end", block_count == 0, name);
  return failure_count;
}

/**
 * Take the lock that another thread has.
 *
 * @param void *argument
 *   The struct locked_table.
 *
 * @return int
 *   0.
 */
static int wait_for_lock(void *argument) {
  struct locked_table *locked = argument;
  atomic_store(&locked->is_waiting, true);
  allocator_internal_block_table_lock(&locked->table);
  atomic_store(&locked->is_done, true);
  allocator_internal_block_table_unlock(&locked->table);
  return 0;
}

/**
 * Take the lock, and start a thread that wants it too.
 *
 * @param struct locked_table *locked
 *   The table.
 * @param thrd_t *thread_out
 *   Receives the thread, which is about to take the lock.
 *
 * @return bool
 *   True when it started. Otherwise nobody has the lock.
 */
static bool lock_and_start_thread(struct locked_table *locked, thrd_t *thread_out) {
  allocator_internal_block_table_start(&locked->table);
  atomic_init(&locked->is_waiting, false);
  atomic_init(&locked->is_done, false);
  allocator_internal_block_table_lock(&locked->table);
  int status = thrd_create(thread_out, wait_for_lock, locked);
  if (status != thrd_success) {
    allocator_internal_block_table_unlock(&locked->table);
    return false;
  }
  bool is_waiting = false;
  while (!is_waiting) {
    thrd_yield();
    is_waiting = atomic_load(&locked->is_waiting);
  }
  return true;
}

/**
 * Hold the lock while another thread wants it.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_lock(void) {
  struct locked_table locked;
  thrd_t thread;
  bool is_started = lock_and_start_thread(&locked, &thread);
  if (!is_started) {
    return unit_test_report("the lock", 0, "the other thread starts");
  }

  // Time enough for the other thread to try it many times.
  const struct timespec duration = {0, 50000000};

  // A sleep that a signal ends early only makes the test easier.
  (void)thrd_sleep(&duration, NULL);
  bool is_done_early = atomic_load(&locked.is_done);
  allocator_internal_block_table_unlock(&locked.table);
  int join_status = thrd_join(thread, NULL);
  bool is_done = atomic_load(&locked.is_done);
  int failure_count = unit_test_report("the lock", !is_done_early, "another thread waits for it");
  failure_count += unit_test_report("the lock", join_status == thrd_success && is_done, "then the other thread gets it");
  return failure_count;
}

/**
 * Ask for a place in a table whose next size doesn't fit.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_largest_table(void) {
  struct counted_table counted;
  bool is_started = start_counted_table(&counted);
  counted.table.capacity = SIZE_MAX / 2 + 1;
  counted.table.reserved_count = counted.table.capacity / 2;
  enum allocator_status status = allocator_internal_block_table_reserve(&counted.table, &counted.source);
  size_t call_count = allocator_counter_calls(&counted.counter);
  bool is_same = counted.table.reserved_count == counted.table.capacity / 2 && counted.table.records == NULL;
  int failure_count = unit_test_report("the largest table", is_started && status == ALLOCATOR_NO_MEMORY && is_same, "it can't grow");
  failure_count += unit_test_report("the largest table", call_count == 0, "the source is never asked");
  return failure_count;
}

/** {@inheritdoc} */
int run_block_table_unit_tests(void) {
  int failure_count = test_random_blocks(32, 20000, "at most 32 blocks, in the smallest table");
  failure_count += test_random_blocks(MOST_BLOCKS, 20000, "at most 2000 blocks");
  failure_count += test_no_first_table();
  failure_count += test_full_table();
  failure_count += test_faster_thread(1, "one place");
  failure_count += test_faster_thread(32, "all places of its table");
  failure_count += test_faster_thread(33, "a table that is larger than ours");
  failure_count += test_lock();
  failure_count += test_largest_table();
  if (failure_count > 0) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
