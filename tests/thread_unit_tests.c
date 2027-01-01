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
 * @file thread_unit_tests.c
 * @brief Use every allocator that allows it on eight threads at once.
 */

#include <stddef.h>
#include <stdbool.h>
#include <threads.h>
#include <test.h>
#include "../include/allocator_counter.h"
#include "../include/allocator_counter_limits.h"
#include "../include/allocator_strict.h"
#include "../include/allocator_stress.h"
#include "chosen_allocator.h"
#include "locked_arena.h"
#include "thread_calls.h"
#include "thread_unit_tests.h"

/**
 * The size of the arena, with room for the blocks of all threads.
 */
#define ARENA_SIZE 400000

/**
 * Use malloc() on eight threads.
 *
 * @return size_t
 *   0 when the test passed; otherwise 1.
 */
static size_t test_malloc(void) {
  const struct allocator *plain = plain_allocator();
  size_t wrong_count = run_thread_calls(plain);
  return unit_test_report("malloc()", "eight threads at once lose no byte", wrong_count == 0);
}

/**
 * Count the calls of eight threads. The same calls on one thread say how many
 * there have to be.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_counter(void) {
  struct allocator_counter counter;
  struct allocator_counter expected_counter;
  const struct allocator *plain = plain_allocator();
  bool is_started = (allocator_counter_start_measuring(&counter, plain) == ALLOCATOR_OK);
  is_started = is_started && allocator_counter_start(&expected_counter, plain) == ALLOCATOR_OK;
  if (!is_started) {
    return unit_test_report("the counter", "two of them start", false);
  }
  struct allocator functions = allocator_counter_functions(&counter);
  struct allocator expected_functions = allocator_counter_functions(&expected_counter);
  size_t wrong_count = run_calls_in_turn(&expected_functions);
  wrong_count += run_thread_calls(&functions);
  size_t call_count = allocator_counter_calls(&counter);
  size_t expected_call_count = allocator_counter_calls(&expected_counter);
  size_t block_count = allocator_counter_blocks(&counter);
  size_t bytes = allocator_counter_bytes(&counter);
  size_t failure_count = unit_test_report("the counter", "eight threads at once lose no byte", wrong_count == 0);
  failure_count += unit_test_report("the counter", "it counts every call of eight threads", call_count == expected_call_count);
  failure_count += unit_test_report("the counter", "no block of eight threads is left, and no byte", block_count == 0 && bytes == 0);
  return failure_count;
}

/**
 * Use the strict allocator on eight threads.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_strict(void) {
  struct allocator_counter counter;
  struct allocator_strict strict;
  const struct allocator *plain = plain_allocator();
  bool is_started = (allocator_counter_start(&counter, plain) == ALLOCATOR_OK);
  struct allocator counting = allocator_counter_functions(&counter);
  is_started = is_started && allocator_strict_start(&strict, 20000, &counting) == ALLOCATOR_OK;
  if (!is_started) {
    return unit_test_report("the strict allocator", "it starts", false);
  }
  struct allocator functions = allocator_strict_functions(&strict);
  size_t wrong_count = run_thread_calls(&functions);
  size_t mistake_count = allocator_strict_finish(&strict);
  size_t block_count = allocator_counter_blocks(&counter);
  size_t failure_count = unit_test_report("the strict allocator", "eight threads at once lose no byte", wrong_count == 0);
  failure_count += unit_test_report("the strict allocator", "eight right threads make no mistake", mistake_count == 0);
  failure_count += unit_test_report("the strict allocator", "no block of eight threads is left at its source", block_count == 0);
  return failure_count;
}

/**
 * Let eight threads use one stress allocator at once, outside of a run.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_stress(void) {
  struct allocator_counter counter;
  struct allocator_stress stress;
  const struct allocator *plain = plain_allocator();
  bool is_started = (allocator_counter_start(&counter, plain) == ALLOCATOR_OK);
  struct allocator counting = allocator_counter_functions(&counter);
  is_started = is_started && allocator_stress_start(&stress, &counting) == ALLOCATOR_OK;
  if (!is_started) {
    return unit_test_report("the stress allocator", "it starts", false);
  }
  struct allocator functions = allocator_stress_functions(&stress);
  size_t wrong_count = run_thread_calls(&functions);
  size_t block_count = allocator_counter_blocks(&counter);
  size_t failure_count = unit_test_report("the stress allocator", "eight threads at once lose no byte", wrong_count == 0);
  failure_count += unit_test_report("the stress allocator", "no block of eight threads is left at its source", block_count == 0);
  return failure_count;
}

/**
 * Use an arena on eight threads, with a lock.
 *
 * @return size_t
 *   0 when the test passed; otherwise 1.
 */
static size_t test_locked_arena(void) {
  static unsigned char memory[ARENA_SIZE];
  struct allocator_arena arena;
  struct locked_arena locked;
  enum allocator_status start_status = allocator_arena_start(&arena, memory, sizeof(memory));
  int lock_status = mtx_init(&locked.lock, mtx_plain);
  if (start_status != ALLOCATOR_OK || lock_status != thrd_success) {
    return unit_test_report("an arena with a lock", "it starts", false);
  }
  locked.arena = allocator_arena_functions(&arena);
  struct allocator functions = locked_arena_functions(&locked);
  size_t wrong_count = run_thread_calls(&functions);
  mtx_destroy(&locked.lock);
  return unit_test_report("an arena with a lock", "eight threads at once lose no byte", wrong_count == 0);
}

/** {@inheritdoc} */
size_t run_thread_unit_tests(void) {
  size_t failure_count = test_malloc();
  failure_count += test_counter();
  failure_count += test_strict();
  failure_count += test_stress();
  failure_count += test_locked_arena();
  return failure_count;
}
