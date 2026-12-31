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
 * @file every_allocator_unit_tests.c
 * @brief The same tests on every allocator of the library.
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <test.h>
#include "../include/allocator.h"
#include "../include/allocator_arena.h"
#include "../include/allocator_counter.h"
#include "../include/allocator_counter_limits.h"
#include "../include/allocator_pool.h"
#include "../include/allocator_strict.h"
#include "../include/allocator_stress.h"
#include "allocator_unit_tests.h"
#include "chosen_allocator.h"
#include "every_allocator_unit_tests.h"
#include "random_calls.h"

/**
 * The random runs on each allocator, each with a seed of its own, from 1 on.
 */
#define SEED_COUNT 3

/**
 * The array of each arena: more than the largest blocks of the random calls
 * need, with the gaps between them.
 */
#define ARENA_SIZE 400000

/**
 * How many bytes of freed blocks the strict allocators keep back.
 */
#define KEPT_SIZE 50000

/**
 * Make random calls to the chosen allocator.
 *
 * @param uint64_t seed
 *   Their seed.
 * @param const char *allocator_name
 *   What to call the allocator.
 *
 * @return int
 *   0 when no byte was lost; otherwise 1.
 */
static int test_random_calls(uint64_t seed, const char *allocator_name) {
  char name[80];
  size_t wrong_count = run_random_calls(seed, 5000, 3000);
  (void)snprintf(name, sizeof(name), "5000 random steps with seed %d lose no byte", (int)seed); // Every int fits.
  return unit_test_report(allocator_name, wrong_count == 0, name);
}

/**
 * Run all tests on one allocator.
 *
 * @param const struct allocator *allocator
 *   The allocator.
 * @param const char *name
 *   What to call it.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_allocator(const struct allocator *allocator, const char *name) {
  printf("The next tests run on %s.\n", name);
  choose_allocator(allocator);
  int status = run_allocator_unit_tests(name);
  int failure_count = (status == EXIT_SUCCESS) ? 0 : 1;
  for (uint64_t seed = 1; seed <= SEED_COUNT; seed++) {
    failure_count += test_random_calls(seed, name);
  }
  choose_allocator(NULL);
  return failure_count;
}

/**
 * Check that an arena is one free piece again after its tests.
 *
 * @param struct allocator_arena *arena
 *   The arena, in the array of these tests.
 * @param const char *name
 *   What to call it.
 *
 * @return int
 *   0 when one block fills it; otherwise 1.
 */
static int check_free_arena(struct allocator_arena *arena, const char *name) {
  struct allocator functions = allocator_arena_functions(arena);
  const void *largest = functions.allocate(ARENA_SIZE - 16, functions.context);
  return unit_test_report(name, largest != NULL, "one block fills the arena at the end");
}

/**
 * Test C's own functions, and a counter that stands before them.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_counter(void) {
  struct allocator_counter counter;
  struct allocator functions;
  const struct allocator *plain = plain_allocator();
  bool is_started = start_plain_counter(&counter, &functions);
  int failure_count = unit_test_report("the counter", is_started, "it starts");
  failure_count += test_allocator(plain, "malloc()");
  failure_count += test_allocator(&functions, "the counter");
  size_t block_count = allocator_counter_blocks(&counter);
  failure_count += unit_test_report("the counter", block_count == 0, "no block is left");
  return failure_count;
}

/**
 * Test an arena.
 *
 * @param unsigned char *memory
 *   Its array, of ARENA_SIZE bytes.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_arena(unsigned char *memory) {
  struct allocator_arena arena;
  enum allocator_status status = allocator_arena_start(&arena, memory, ARENA_SIZE);
  if (status != ALLOCATOR_OK) {
    return unit_test_report("the arena", 0, "it starts");
  }
  struct allocator functions = allocator_arena_functions(&arena);
  int failure_count = test_allocator(&functions, "the arena");
  failure_count += check_free_arena(&arena, "the arena");
  return failure_count;
}

/**
 * Test a counter that measures an arena.
 *
 * @param unsigned char *memory
 *   The array of the arena, of ARENA_SIZE bytes.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_measured_arena(unsigned char *memory) {
  struct allocator_arena arena;
  struct allocator_counter counter;
  bool is_started = (allocator_arena_start(&arena, memory, ARENA_SIZE) == ALLOCATOR_OK);
  struct allocator pieces = allocator_arena_functions(&arena);
  is_started = is_started && allocator_counter_start_measuring(&counter, &pieces) == ALLOCATOR_OK;
  if (!is_started) {
    return unit_test_report("a counter on an arena", 0, "both of them start");
  }
  struct allocator functions = allocator_counter_functions(&counter);
  int failure_count = test_allocator(&functions, "a counter on an arena, which measures");
  size_t block_count = allocator_counter_blocks(&counter);
  size_t byte_count = allocator_counter_bytes(&counter);
  failure_count += unit_test_report("a counter on an arena", block_count == 0 && byte_count == 0, "no block and no byte is left");
  failure_count += check_free_arena(&arena, "a counter on an arena");
  return failure_count;
}

/**
 * Test three pools behind each other. The last one has blocks for the largest request of
 * all tests, 4,000 bytes, and each has one for every slot of the random calls.
 *
 * @param unsigned char *memory
 *   The array of all three.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_pools(unsigned char *memory) {
  struct allocator_pool small_pool;
  struct allocator_pool middle_pool;
  struct allocator_pool large_pool;
  bool is_started = (allocator_pool_start(&large_pool, 4000, memory, 200000) == ALLOCATOR_OK);
  struct allocator large_functions = allocator_pool_functions(&large_pool);
  is_started = is_started && allocator_pool_start(&middle_pool, 800, memory + 200000, 40000) == ALLOCATOR_OK;
  is_started = is_started && allocator_pool_set_larger(&middle_pool, &large_functions) == ALLOCATOR_OK;
  struct allocator middle_functions = allocator_pool_functions(&middle_pool);
  is_started = is_started && allocator_pool_start(&small_pool, 80, memory + 240000, 4000) == ALLOCATOR_OK;
  is_started = is_started && allocator_pool_set_larger(&small_pool, &middle_functions) == ALLOCATOR_OK;
  if (!is_started) {
    return unit_test_report("three pools", 0, "all of them start");
  }
  struct allocator functions = allocator_pool_functions(&small_pool);
  return test_allocator(&functions, "three pools");
}

/**
 * Test a strict allocator. The tests make no mistake, so it has to tell none.
 *
 * @param const struct allocator *source
 *   Where its blocks come from.
 * @param const char *name
 *   What to call it.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_strict(const struct allocator *source, const char *name) {
  struct allocator_strict strict;
  enum allocator_status status = allocator_strict_start(&strict, KEPT_SIZE, source);
  if (status != ALLOCATOR_OK) {
    return unit_test_report(name, 0, "it starts");
  }
  struct allocator functions = allocator_strict_functions(&strict);
  int failure_count = test_allocator(&functions, name);
  size_t mistake_count = allocator_strict_finish(&strict);
  failure_count += unit_test_report(name, mistake_count == 0, "it tells no mistake");
  return failure_count;
}

/**
 * Test a strict allocator on an arena.
 *
 * @param unsigned char *memory
 *   The array of the arena, of ARENA_SIZE bytes.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_strict_arena(unsigned char *memory) {
  struct allocator_arena arena;
  enum allocator_status status = allocator_arena_start(&arena, memory, ARENA_SIZE);
  if (status != ALLOCATOR_OK) {
    return unit_test_report("a strict allocator on an arena", 0, "the arena starts");
  }
  struct allocator pieces = allocator_arena_functions(&arena);
  int failure_count = test_strict(&pieces, "a strict allocator on an arena");
  failure_count += check_free_arena(&arena, "a strict allocator on an arena");
  return failure_count;
}

/**
 * Run the tests on a stress allocator, outside of a run. It hands each request to its
 * source then, here a strict allocator.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_stress(void) {
  struct allocator_strict strict;
  struct allocator_stress stress;
  const struct allocator *plain = plain_allocator();
  bool is_started = (allocator_strict_start(&strict, KEPT_SIZE, plain) == ALLOCATOR_OK);
  struct allocator strict_functions = allocator_strict_functions(&strict);
  is_started = is_started && allocator_stress_start(&stress, &strict_functions) == ALLOCATOR_OK;
  if (!is_started) {
    return unit_test_report("the stress allocator", 0, "it starts");
  }
  struct allocator functions = allocator_stress_functions(&stress);
  int failure_count = test_allocator(&functions, "the stress allocator");
  size_t mistake_count = allocator_strict_finish(&strict);
  failure_count += unit_test_report("the stress allocator", mistake_count == 0, "its source sees no mistake, and gets every block back");
  return failure_count;
}

/** {@inheritdoc} */
int run_every_allocator_unit_tests(void) {
  const struct allocator *plain = plain_allocator();
  int failure_count = test_counter();
  failure_count += test_strict(plain, "the strict allocator");
  failure_count += test_stress();
  unsigned char *memory = allocator_allocate(ARENA_SIZE, 1);
  if (memory == NULL) {
    // The group fails anyway.
    (void)unit_test_report("an array for the arenas and the pools", 0, "it is there");
    return EXIT_FAILURE;
  }
  failure_count += test_arena(memory);
  failure_count += test_measured_arena(memory);
  failure_count += test_strict_arena(memory);
  failure_count += test_pools(memory);
  allocator_free(memory);
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
