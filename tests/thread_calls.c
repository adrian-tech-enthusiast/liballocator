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
 * @file thread_calls.c
 * @brief The same random calls, on eight threads at once and on one after the other.
 */

#include <stddef.h>
#include <stdint.h>
#include <test_threads.h>
#include "chosen_allocator.h"
#include "random_calls.h"
#include "thread_calls.h"

/**
 * The work of one thread.
 */
struct thread_work {

  /**
   * The seed of its random calls.
   *
   * @var uint64_t seed.
   */
  uint64_t seed;

  /**
   * What run_random_calls() gave.
   *
   * @var size_t wrong_count.
   */
  size_t wrong_count;
};

/**
 * Give each thread its work.
 *
 * @param struct thread_work works_out[THREAD_COUNT]
 *   Receives the work of all threads.
 * @param void *arguments_out[THREAD_COUNT]
 *   Receives the address of each work.
 */
static void prepare_works(struct thread_work works_out[THREAD_COUNT], void *arguments_out[THREAD_COUNT]) {
  for (size_t i = 0; i < THREAD_COUNT; i++) {
    works_out[i].seed = i + 1;
    works_out[i].wrong_count = 0;
    arguments_out[i] = &works_out[i];
  }
}

/**
 * Add up what went wrong in all threads.
 *
 * @param const struct thread_work works[THREAD_COUNT]
 *   Their work, which is done.
 *
 * @return size_t
 *   The sum.
 */
static size_t sum_wrong_counts(const struct thread_work works[THREAD_COUNT]) {
  size_t wrong_count = 0;
  for (size_t i = 0; i < THREAD_COUNT; i++) {
    wrong_count += works[i].wrong_count;
  }
  return wrong_count;
}

/**
 * Make the calls of one thread, and keep what was wrong in its work.
 *
 * @param struct thread_work *work
 *   The work.
 */
static void make_calls(struct thread_work *work) {
  work->wrong_count = run_random_calls(work->seed, 2000, 200);
}

/**
 * Make the calls of one thread, for unit_test_run_threads().
 *
 * @param void *argument
 *   Its struct thread_work.
 *
 * @return size_t
 *   0.
 */
static size_t do_work(void *argument) {
  make_calls(argument);
  return 0;
}

/** {@inheritdoc} */
size_t run_thread_calls(const struct allocator *functions) {
  struct thread_work works[THREAD_COUNT];
  void *arguments[THREAD_COUNT];
  prepare_works(works, arguments);
  choose_allocator(functions);
  size_t failed_count = unit_test_run_threads(do_work, arguments, THREAD_COUNT);
  choose_allocator(NULL);
  return failed_count + sum_wrong_counts(works);
}

/** {@inheritdoc} */
size_t run_calls_in_turn(const struct allocator *functions) {
  struct thread_work works[THREAD_COUNT];
  void *arguments[THREAD_COUNT];
  prepare_works(works, arguments);
  choose_allocator(functions);
  for (size_t i = 0; i < THREAD_COUNT; i++) {
    make_calls(&works[i]);
  }
  choose_allocator(NULL);
  return sum_wrong_counts(works);
}
