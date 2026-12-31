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
 * @brief The answers that every allocator gives when there is none.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <test.h>
#include "../include/allocator_arena.h"
#include "../include/allocator_counter.h"
#include "../include/allocator_counter_failures.h"
#include "../include/allocator_counter_limits.h"
#include "../include/allocator_pool.h"
#include "../include/allocator_stress.h"
#include "../include/allocator_strict.h"
#include "chosen_allocator.h"
#include "null_unit_tests.h"

/**
 * Check that a counter refuses the functions of an allocator that isn't there.
 *
 * @param struct allocator functions
 *   The functions.
 * @param const char *name
 *   Whose they are.
 *
 * @return int
 *   0 when there is no function, and the counter doesn't start; otherwise 1.
 */
static int check_functions(struct allocator functions, const char *name) {
  struct allocator_counter counter;
  bool is_empty = functions.allocate == NULL && functions.resize == NULL && functions.release == NULL;
  enum allocator_status start_status = allocator_counter_start(&counter, &functions);
  return unit_test_report("the functions of NULL", is_empty && start_status == ALLOCATOR_BAD_ARGUMENT, name);
}

/**
 * Ask for the functions of each allocator.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_functions(void) {
  struct allocator counter = allocator_counter_functions(NULL);
  struct allocator strict = allocator_strict_functions(NULL);
  struct allocator stress = allocator_stress_functions(NULL);
  struct allocator arena = allocator_arena_functions(NULL);
  struct allocator pool = allocator_pool_functions(NULL);
  int failure_count = check_functions(counter, "a counter");
  failure_count += check_functions(strict, "a strict allocator");
  failure_count += check_functions(stress, "a stress allocator");
  failure_count += check_functions(arena, "an arena");
  failure_count += check_functions(pool, "a pool");
  return failure_count;
}

/**
 * Check that a function gives SIZE_MAX, and no 0 that looks like a result.
 *
 * @param size_t number
 *   What it gave.
 * @param const char *name
 *   Its name.
 *
 * @return int
 *   0 when it is SIZE_MAX; otherwise 1.
 */
static int check_number(size_t number, const char *name) {
  return unit_test_report(name, number == SIZE_MAX, "SIZE_MAX for NULL");
}

/**
 * Ask a counter and a strict allocator for each number.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_counted_numbers(void) {
  size_t block_count = allocator_counter_blocks(NULL);
  size_t context_count = allocator_counter_blocks_of_context(NULL);
  size_t call_count = allocator_counter_calls(NULL);
  size_t byte_count = allocator_counter_bytes(NULL);
  size_t peak = allocator_counter_peak(NULL);
  size_t mistake_count = allocator_strict_check(NULL);
  size_t last_mistake_count = allocator_strict_finish(NULL);
  int failure_count = check_number(block_count, "allocator_counter_blocks()");
  failure_count += check_number(context_count, "allocator_counter_blocks_of_context()");
  failure_count += check_number(call_count, "allocator_counter_calls()");
  failure_count += check_number(byte_count, "allocator_counter_bytes()");
  failure_count += check_number(peak, "allocator_counter_peak()");
  failure_count += check_number(mistake_count, "allocator_strict_check()");
  failure_count += check_number(last_mistake_count, "allocator_strict_finish()");
  return failure_count;
}

/**
 * Ask an arena and a pool for each number.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_numbers_of_arrays(void) {
  size_t needed_size = allocator_arena_needed_size(NULL);
  size_t free_size = allocator_arena_free_bytes(NULL);
  size_t largest_size = allocator_arena_largest_block(NULL);
  size_t capacity = allocator_pool_capacity(NULL);
  size_t needed_count = allocator_pool_needed_blocks(NULL);
  int failure_count = check_number(needed_size, "allocator_arena_needed_size()");
  failure_count += check_number(free_size, "allocator_arena_free_bytes()");
  failure_count += check_number(largest_size, "allocator_arena_largest_block()");
  failure_count += check_number(capacity, "allocator_pool_capacity()");
  failure_count += check_number(needed_count, "allocator_pool_needed_blocks()");
  return failure_count;
}

/**
 * Call each function that changes something: the ones with a status refuse, and the
 * others do nothing.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_changes(void) {
  enum allocator_status limit_status = allocator_counter_limit_total(NULL, 1);
  const struct allocator *plain = plain_allocator();
  enum allocator_status larger_status = allocator_pool_set_larger(NULL, plain);
  enum allocator_status block_status = allocator_counter_limit_block(NULL, 1);
  allocator_counter_fail_once(NULL, 1);
  allocator_counter_fail_from(NULL, 1);
  allocator_counter_fail_none(NULL);
  allocator_strict_set_report(NULL, NULL, NULL);
  allocator_stress_set_seed(NULL, 1);
  int failure_count = unit_test_report("allocator_counter_limit_total()", limit_status == ALLOCATOR_BAD_ARGUMENT, "NULL is refused");
  failure_count += unit_test_report("allocator_counter_limit_block()", block_status == ALLOCATOR_BAD_ARGUMENT, "NULL is refused");
  failure_count += unit_test_report("allocator_pool_set_larger()", larger_status == ALLOCATOR_BAD_ARGUMENT, "NULL in place of the pool is refused");
  return failure_count;
}

/**
 * Install each allocator without one. In this program an allocator is set already, so a status
 * that says so would mean that the arguments aren't looked at first.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_installs(void) {
  unsigned char memory[1000];
  enum allocator_status measuring_status = allocator_counter_install_measuring(NULL);
  enum allocator_status strict_status = allocator_strict_install(NULL, 0);
  enum allocator_status stress_status = allocator_stress_install(NULL);
  enum allocator_status arena_status = allocator_arena_install(NULL, memory, sizeof(memory));
  enum allocator_status pool_status = allocator_pool_install(NULL, 1, memory, sizeof(memory));
  int failure_count = unit_test_report("allocator_counter_install_measuring()", measuring_status == ALLOCATOR_BAD_ARGUMENT, "NULL is refused");
  failure_count += unit_test_report("allocator_strict_install()", strict_status == ALLOCATOR_BAD_ARGUMENT, "NULL is refused");
  failure_count += unit_test_report("allocator_stress_install()", stress_status == ALLOCATOR_BAD_ARGUMENT, "NULL is refused");
  failure_count += unit_test_report("allocator_arena_install()", arena_status == ALLOCATOR_BAD_ARGUMENT, "NULL in place of the arena is refused");
  failure_count += unit_test_report("allocator_pool_install()", pool_status == ALLOCATOR_BAD_ARGUMENT, "NULL in place of the pool is refused");
  return failure_count;
}

/**
 * Install an arena and a pool in an array that can't hold a block. The status says what is
 * wrong with the call, and not that it comes too late.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_installs_in_arrays(void) {
  _Alignas(max_align_t) unsigned char memory[1000];
  struct allocator_arena arena;
  struct allocator_pool pool;
  enum allocator_status arena_status = allocator_arena_install(&arena, NULL, sizeof(memory));
  enum allocator_status short_arena_status = allocator_arena_install(&arena, memory, 8);
  enum allocator_status pool_status = allocator_pool_install(&pool, 1, NULL, sizeof(memory));
  enum allocator_status short_pool_status = allocator_pool_install(&pool, 100, memory, 99);
  enum allocator_status empty_status = allocator_pool_install(&pool, 0, memory, sizeof(memory));
  int failure_count = unit_test_report("allocator_arena_install()", arena_status == ALLOCATOR_BAD_ARGUMENT, "NULL in place of the array is refused");
  failure_count += unit_test_report("allocator_arena_install()", short_arena_status == ALLOCATOR_BAD_ARGUMENT, "an array of 8 bytes is refused");
  failure_count += unit_test_report("allocator_pool_install()", pool_status == ALLOCATOR_BAD_ARGUMENT, "NULL in place of the array is refused");
  failure_count += unit_test_report("allocator_pool_install()", short_pool_status == ALLOCATOR_BAD_ARGUMENT, "99 bytes for a block of 100 are refused");
  failure_count += unit_test_report("allocator_pool_install()", empty_status == ALLOCATOR_BAD_ARGUMENT, "blocks without a byte are refused");
  return failure_count;
}

/** {@inheritdoc} */
int run_null_unit_tests(void) {
  int failure_count = test_functions();
  failure_count += test_counted_numbers();
  failure_count += test_numbers_of_arrays();
  failure_count += test_changes();
  failure_count += test_installs();
  failure_count += test_installs_in_arrays();
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
