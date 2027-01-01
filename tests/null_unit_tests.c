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
 * @file null_unit_tests.c
 * @brief The answers that every allocator gives when there is none, or when nobody started it.
 */

#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <test.h>
#include "../include/allocator_arena.h"
#include "../include/allocator_counter.h"
#include "../include/allocator_counter_failures.h"
#include "../include/allocator_counter_groups.h"
#include "../include/allocator_counter_limits.h"
#include "../include/allocator_pool.h"
#include "../include/allocator_stress.h"
#include "../include/allocator_strict.h"
#include "chosen_allocator.h"
#include "null_unit_tests.h"

/**
 * One allocator of each kind that can't work.
 */
struct unready_allocators {

  /**
   * What is wrong with them, for the lines of the tests.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The counter.
   *
   * @var struct allocator_counter *counter.
   */
  struct allocator_counter *counter;

  /**
   * The strict allocator.
   *
   * @var struct allocator_strict *strict.
   */
  struct allocator_strict *strict;

  /**
   * The stress allocator.
   *
   * @var struct allocator_stress *stress.
   */
  struct allocator_stress *stress;

  /**
   * The arena.
   *
   * @var struct allocator_arena *arena.
   */
  struct allocator_arena *arena;

  /**
   * The pool.
   *
   * @var struct allocator_pool *pool.
   */
  struct allocator_pool *pool;
};

/**
 * Report one check, with what is wrong with the allocator in its line.
 *
 * @param const struct unready_allocators *unready
 *   The allocators.
 * @param const char *name
 *   What was asked.
 * @param bool is_passed
 *   True when the answer is right.
 *
 * @return size_t
 *   0 when it is; otherwise 1.
 */
static size_t report_unready(const struct unready_allocators *unready, const char *name, bool is_passed) {
  return unit_test_report(name, unready->name, is_passed);
}

/**
 * Check that a counter refuses the functions of an allocator that isn't there.
 *
 * @param const struct unready_allocators *unready
 *   The allocators.
 * @param struct allocator functions
 *   The functions of one of them.
 * @param const char *name
 *   Which call gave them.
 *
 * @return size_t
 *   0 when there is no function, and the counter doesn't start; otherwise 1.
 */
static size_t check_functions(const struct unready_allocators *unready, struct allocator functions, const char *name) {
  struct allocator_counter counter;
  bool is_empty = functions.allocate == NULL && functions.resize == NULL && functions.release == NULL;
  enum allocator_status start_status = allocator_counter_start(&counter, &functions);
  return report_unready(unready, name, is_empty && start_status == ALLOCATOR_BAD_ARGUMENT);
}

/**
 * Ask for the functions of each allocator.
 *
 * @param const struct unready_allocators *unready
 *   The allocators.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_functions(const struct unready_allocators *unready) {
  struct allocator counter = allocator_counter_functions(unready->counter);
  struct allocator strict = allocator_strict_functions(unready->strict);
  struct allocator stress = allocator_stress_functions(unready->stress);
  struct allocator arena = allocator_arena_functions(unready->arena);
  struct allocator pool = allocator_pool_functions(unready->pool);
  size_t failure_count = check_functions(unready, counter, "allocator_counter_functions()");
  failure_count += check_functions(unready, strict, "allocator_strict_functions()");
  failure_count += check_functions(unready, stress, "allocator_stress_functions()");
  failure_count += check_functions(unready, arena, "allocator_arena_functions()");
  failure_count += check_functions(unready, pool, "allocator_pool_functions()");
  return failure_count;
}

/**
 * Check that a function gives SIZE_MAX, and no 0 that looks like a result.
 *
 * @param const struct unready_allocators *unready
 *   The allocators.
 * @param size_t number
 *   What it gave.
 * @param const char *name
 *   Its name.
 *
 * @return size_t
 *   0 when it is SIZE_MAX; otherwise 1.
 */
static size_t check_number(const struct unready_allocators *unready, size_t number, const char *name) {
  return report_unready(unready, name, number == SIZE_MAX);
}

/**
 * Ask a counter and a strict allocator for each number.
 *
 * @param const struct unready_allocators *unready
 *   The allocators.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_counted_numbers(const struct unready_allocators *unready) {
  size_t block_count = allocator_counter_blocks(unready->counter);
  size_t context_count = allocator_counter_blocks_for_groups(unready->counter);
  size_t call_count = allocator_counter_calls(unready->counter);
  size_t byte_count = allocator_counter_bytes(unready->counter);
  size_t peak = allocator_counter_peak(unready->counter);
  size_t mistake_count = allocator_strict_check(unready->strict);
  size_t last_mistake_count = allocator_strict_finish(unready->strict);
  size_t failure_count = check_number(unready, block_count, "allocator_counter_blocks()");
  failure_count += check_number(unready, context_count, "allocator_counter_blocks_for_groups()");
  failure_count += check_number(unready, call_count, "allocator_counter_calls()");
  failure_count += check_number(unready, byte_count, "allocator_counter_bytes()");
  failure_count += check_number(unready, peak, "allocator_counter_peak()");
  failure_count += check_number(unready, mistake_count, "allocator_strict_check()");
  failure_count += check_number(unready, last_mistake_count, "allocator_strict_finish()");
  return failure_count;
}

/**
 * Ask an arena and a pool for each number.
 *
 * @param const struct unready_allocators *unready
 *   The allocators.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_numbers_of_arrays(const struct unready_allocators *unready) {
  size_t needed_size = allocator_arena_needed_size(unready->arena);
  size_t free_size = allocator_arena_free_bytes(unready->arena);
  size_t largest_size = allocator_arena_largest_block(unready->arena);
  size_t capacity = allocator_pool_capacity(unready->pool);
  size_t needed_count = allocator_pool_needed_blocks(unready->pool);
  size_t failure_count = check_number(unready, needed_size, "allocator_arena_needed_size()");
  failure_count += check_number(unready, free_size, "allocator_arena_free_bytes()");
  failure_count += check_number(unready, largest_size, "allocator_arena_largest_block()");
  failure_count += check_number(unready, capacity, "allocator_pool_capacity()");
  failure_count += check_number(unready, needed_count, "allocator_pool_needed_blocks()");
  return failure_count;
}

/**
 * Take a finding, and do nothing with it.
 *
 * @param const struct allocator_finding *finding
 *   Not used.
 * @param void *context
 *   Not used.
 */
static void tell_nobody(const struct allocator_finding *finding, void *context) {
  (void)finding;
  (void)context;
}

/**
 * Call each function that changes something: the ones with a status refuse, and the
 * others do nothing.
 *
 * @param const struct unready_allocators *unready
 *   The allocators.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_changes(const struct unready_allocators *unready) {
  enum allocator_status limit_status = allocator_counter_limit_total(unready->counter, 1);
  const struct allocator *plain = plain_allocator();
  enum allocator_status larger_status = allocator_pool_set_larger(unready->pool, plain);
  enum allocator_status block_status = allocator_counter_limit_block(unready->counter, 1);
  allocator_counter_fail_once(unready->counter, 1);
  allocator_counter_fail_from(unready->counter, 1);
  allocator_counter_fail_none(unready->counter);
  allocator_strict_set_report(unready->strict, tell_nobody, NULL);
  allocator_stress_set_seed(unready->stress, 1);
  size_t failure_count = report_unready(unready, "allocator_counter_limit_total()", limit_status == ALLOCATOR_BAD_ARGUMENT);
  failure_count += report_unready(unready, "allocator_counter_limit_block()", block_status == ALLOCATOR_BAD_ARGUMENT);
  failure_count += report_unready(unready, "allocator_pool_set_larger()", larger_status == ALLOCATOR_BAD_ARGUMENT);
  return failure_count;
}

/**
 * Count how often this job is called. It needs no memory.
 *
 * @param void *context
 *   The count, a size_t.
 *
 * @return enum allocator_job_result
 *   ALLOCATOR_JOB_DONE.
 */
static enum allocator_job_result count_call(void *context) {
  size_t *call_count = context;
  (*call_count)++;
  return ALLOCATOR_JOB_DONE;
}

/**
 * Run a job with a counter and with a stress allocator. It is never called, and no run is
 * right.
 *
 * @param const struct unready_allocators *unready
 *   The allocators.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_runs(const struct unready_allocators *unready) {
  size_t call_count = 0;
  const struct allocator_counter_job job = {.run = count_call, .context = &call_count};
  const struct allocator_round round = {.kind = ALLOCATOR_ROUND_ONE, .first = 1};
  struct allocator_counter_report alone = allocator_counter_fail_each(unready->counter, 1, count_call, &call_count);
  struct allocator_counter_report all_after = allocator_counter_fail_from_each(unready->counter, 1, count_call, &call_count);
  struct allocator_counter_result both_ways = allocator_counter_fail_both_ways(unready->counter, &job);
  struct allocator_stress_report run = allocator_stress_run(unready->stress, 1, count_call, &call_count);
  struct allocator_stress_report repeated = allocator_stress_repeat(unready->stress, &round, count_call, &call_count);
  const char *text = (unready->counter == NULL) ? "there is no counter" : "the counter wasn't started";
  bool is_text_right = (strcmp(both_ways.text, text) == 0);
  size_t failure_count = report_unready(unready, "allocator_counter_fail_each()", alone.wrong_count == 1);
  failure_count += report_unready(unready, "allocator_counter_fail_from_each()", all_after.wrong_count == 1);
  failure_count += report_unready(unready, "allocator_counter_fail_both_ways()", !both_ways.is_right && is_text_right);
  failure_count += report_unready(unready, "allocator_stress_run()", run.problem == ALLOCATOR_STRESS_NOT_RUN);
  failure_count += report_unready(unready, "allocator_stress_repeat()", repeated.problem == ALLOCATOR_STRESS_NOT_RUN);
  failure_count += report_unready(unready, "none of these calls runs the job", call_count == 0);
  return failure_count;
}

/**
 * Ask allocators that can't work for everything.
 *
 * @param const struct unready_allocators *unready
 *   The allocators.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_unready(const struct unready_allocators *unready) {
  size_t failure_count = test_functions(unready);
  failure_count += test_counted_numbers(unready);
  failure_count += test_numbers_of_arrays(unready);
  failure_count += test_changes(unready);
  failure_count += test_runs(unready);
  return failure_count;
}

/**
 * Ask allocators that nobody started, and look at their bytes afterwards.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_unstarted(void) {
  static struct allocator_counter counter;
  static struct allocator_strict strict;
  static struct allocator_stress stress;
  static struct allocator_arena arena;
  static struct allocator_pool pool;
  const struct unready_allocators unstarted = {.name = "nobody started it", .counter = &counter, .strict = &strict, .stress = &stress, .arena = &arena, .pool = &pool};
  size_t failure_count = test_unready(&unstarted);
  bool is_counter_same = atomic_load(&counter.first_failure) == 0 && atomic_load(&counter.last_failure) == 0 && atomic_load(&counter.block_limit) == 0;
  failure_count += unit_test_report("a counter that nobody started", "it is as it was", is_counter_same);
  failure_count += unit_test_report("a strict allocator that nobody started", "it is as it was", strict.report == NULL);
  failure_count += unit_test_report("a stress allocator that nobody started", "it is as it was", stress.seed == 0);
  return failure_count;
}

/**
 * Install each allocator without one. In this program an allocator is set already, so a status
 * that says so would mean that the arguments aren't looked at first.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_installs(void) {
  unsigned char memory[1000];
  enum allocator_status measuring_status = allocator_counter_install_measuring(NULL);
  enum allocator_status strict_status = allocator_strict_install(NULL, 0);
  enum allocator_status stress_status = allocator_stress_install(NULL);
  enum allocator_status arena_status = allocator_arena_install(NULL, memory, sizeof(memory));
  enum allocator_status pool_status = allocator_pool_install(NULL, 1, memory, sizeof(memory));
  size_t failure_count = unit_test_report("allocator_counter_install_measuring()", "NULL is refused", measuring_status == ALLOCATOR_BAD_ARGUMENT);
  failure_count += unit_test_report("allocator_strict_install()", "NULL is refused", strict_status == ALLOCATOR_BAD_ARGUMENT);
  failure_count += unit_test_report("allocator_stress_install()", "NULL is refused", stress_status == ALLOCATOR_BAD_ARGUMENT);
  failure_count += unit_test_report("allocator_arena_install()", "NULL in place of the arena is refused", arena_status == ALLOCATOR_BAD_ARGUMENT);
  failure_count += unit_test_report("allocator_pool_install()", "NULL in place of the pool is refused", pool_status == ALLOCATOR_BAD_ARGUMENT);
  return failure_count;
}

/**
 * Install an arena and a pool in an array that can't hold a block. The status says what is
 * wrong with the call, and not that it comes too late.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_installs_in_arrays(void) {
  _Alignas(max_align_t) unsigned char memory[1000];
  struct allocator_arena arena;
  struct allocator_pool pool;
  enum allocator_status arena_status = allocator_arena_install(&arena, NULL, sizeof(memory));
  enum allocator_status short_arena_status = allocator_arena_install(&arena, memory, 8);
  enum allocator_status pool_status = allocator_pool_install(&pool, 1, NULL, sizeof(memory));
  enum allocator_status short_pool_status = allocator_pool_install(&pool, 100, memory, 99);
  enum allocator_status empty_status = allocator_pool_install(&pool, 0, memory, sizeof(memory));
  size_t failure_count = unit_test_report("allocator_arena_install()", "NULL in place of the array is refused", arena_status == ALLOCATOR_BAD_ARGUMENT);
  failure_count += unit_test_report("allocator_arena_install()", "an array of 8 bytes is refused", short_arena_status == ALLOCATOR_BAD_ARGUMENT);
  failure_count += unit_test_report("allocator_pool_install()", "NULL in place of the array is refused", pool_status == ALLOCATOR_BAD_ARGUMENT);
  failure_count += unit_test_report("allocator_pool_install()", "99 bytes for a block of 100 are refused", short_pool_status == ALLOCATOR_BAD_ARGUMENT);
  failure_count += unit_test_report("allocator_pool_install()", "blocks without a byte are refused", empty_status == ALLOCATOR_BAD_ARGUMENT);
  return failure_count;
}

/** {@inheritdoc} */
size_t run_null_unit_tests(void) {
  const struct unready_allocators nobody = {.name = "NULL is refused", .counter = NULL, .strict = NULL, .stress = NULL, .arena = NULL, .pool = NULL};
  size_t failure_count = test_unready(&nobody);
  failure_count += test_unstarted();
  failure_count += test_installs();
  failure_count += test_installs_in_arrays();
  return failure_count;
}
