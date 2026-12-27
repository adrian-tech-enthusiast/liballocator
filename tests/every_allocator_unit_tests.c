#include <stdio.h>
#include <stdlib.h>
#include <test.h>
#include "../include/allocator.h"
#include "../include/allocator_arena.h"
#include "../include/allocator_counter.h"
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
  int failure_count = 0;
  int status = run_allocator_unit_tests();
  if (status == EXIT_FAILURE) {
    failure_count++;
  }
  for (uint64_t seed = 1; seed <= SEED_COUNT; seed++) {
    char test_name[80];
    size_t wrong_count = run_random_calls(seed, 5000, 3000);
    snprintf(test_name, sizeof(test_name), "5000 random steps with seed %d lose no byte", (int)seed);
    failure_count += unit_test_report("all three functions", wrong_count == 0, test_name);
  }
  choose_allocator(NULL);
  return failure_count;
}

/**
 * Test all allocators, with an array for each arena.
 *
 * @param unsigned char *memory
 *   The array of the first arena.
 * @param unsigned char *counted_memory
 *   The array of the arena behind a counter.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_all(unsigned char *memory, unsigned char *counted_memory) {
  struct allocator_counter counter;
  struct allocator_arena arena;
  struct allocator_arena counted_arena;
  struct allocator_counter arena_counter;
  const struct allocator *plain = plain_allocator();
  int start_failures = allocator_counter_start(&counter, plain);
  start_failures += allocator_arena_start(&arena, memory, ARENA_SIZE);
  start_failures += allocator_arena_start(&counted_arena, counted_memory, ARENA_SIZE);
  struct allocator counted_functions = allocator_arena_functions(&counted_arena);
  start_failures += allocator_counter_start_measuring(&arena_counter, &counted_functions);
  if (start_failures > 0) {
    return unit_test_report("the allocators", 0, "all of them start");
  }

  struct allocator counter_functions = allocator_counter_functions(&counter);
  struct allocator arena_functions = allocator_arena_functions(&arena);
  struct allocator arena_counter_functions = allocator_counter_functions(&arena_counter);
  int failure_count = test_allocator(plain, "malloc()");
  failure_count += test_allocator(&counter_functions, "the counter");
  failure_count += test_allocator(&arena_functions, "the arena");
  failure_count += test_allocator(&arena_counter_functions, "a counter on an arena, which measures");

  // Everything was freed, so each arena is one free piece again.
  size_t block_count = allocator_counter_blocks(&counter);
  size_t arena_block_count = allocator_counter_blocks(&arena_counter);
  size_t arena_bytes = allocator_counter_bytes(&arena_counter);
  void *largest = arena_functions.allocate(ARENA_SIZE - 16, &arena);
  void *counted_largest = counted_functions.allocate(ARENA_SIZE - 16, &counted_arena);
  failure_count += unit_test_report("the counter", block_count == 0, "no block is left");
  failure_count += unit_test_report("a counter on an arena", arena_block_count == 0 && arena_bytes == 0, "no block and no byte is left");
  failure_count += unit_test_report("the arena", largest != NULL, "one block fills it at the end");
  failure_count += unit_test_report("the arena behind the counter", counted_largest != NULL, "one block fills it at the end");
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
  int start_failures = allocator_pool_start(&large_pool, memory, 200000, 4000);
  struct allocator large_functions = allocator_pool_functions(&large_pool);
  start_failures += allocator_pool_start(&middle_pool, memory + 200000, 40000, 800);
  start_failures += allocator_pool_set_larger(&middle_pool, &large_functions);
  struct allocator middle_functions = allocator_pool_functions(&middle_pool);
  start_failures += allocator_pool_start(&small_pool, memory + 240000, 4000, 80);
  start_failures += allocator_pool_set_larger(&small_pool, &middle_functions);
  if (start_failures > 0) {
    return unit_test_report("three pools", 0, "all of them start");
  }
  struct allocator functions = allocator_pool_functions(&small_pool);
  return test_allocator(&functions, "three pools");
}

/**
 * Test the strict allocator, on malloc() and on an arena. The tests make no
 * mistake, so it has to tell none.
 *
 * @param unsigned char *memory
 *   The array of the arena.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_strict(unsigned char *memory) {
  struct allocator_strict strict;
  struct allocator_arena arena;
  struct allocator_strict arena_strict;
  const struct allocator *plain = plain_allocator();
  int start_failures = allocator_strict_start(&strict, plain, KEPT_SIZE);
  start_failures += allocator_arena_start(&arena, memory, ARENA_SIZE);
  struct allocator arena_functions = allocator_arena_functions(&arena);
  start_failures += allocator_strict_start(&arena_strict, &arena_functions, KEPT_SIZE);
  if (start_failures > 0) {
    return unit_test_report("the strict allocators", 0, "both of them start");
  }
  struct allocator strict_functions = allocator_strict_functions(&strict);
  struct allocator arena_strict_functions = allocator_strict_functions(&arena_strict);
  int failure_count = test_allocator(&strict_functions, "the strict allocator");
  failure_count += test_allocator(&arena_strict_functions, "a strict allocator on an arena");
  size_t mistake_count = allocator_strict_finish(&strict);
  size_t arena_mistake_count = allocator_strict_finish(&arena_strict);
  void *largest = arena_functions.allocate(ARENA_SIZE - 16, &arena);
  failure_count += unit_test_report("the strict allocator", mistake_count == 0, "it tells no mistake");
  failure_count += unit_test_report("a strict allocator on an arena", arena_mistake_count == 0, "it tells no mistake");
  failure_count += unit_test_report("the arena behind the strict allocator", largest != NULL, "one block fills it at the end");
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
  int start_failures = allocator_strict_start(&strict, plain, KEPT_SIZE);
  struct allocator strict_functions = allocator_strict_functions(&strict);
  start_failures += allocator_stress_start(&stress, &strict_functions);
  if (start_failures > 0) {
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
  unsigned char *memory = allocator_allocate(ARENA_SIZE, 1);
  unsigned char *counted_memory = allocator_allocate(ARENA_SIZE, 1);
  int failure_count = 1;
  if (memory != NULL && counted_memory != NULL) {
    failure_count = test_all(memory, counted_memory);
    failure_count += test_pools(memory);
    failure_count += test_strict(memory);
    failure_count += test_stress();
  }
  allocator_free(memory);
  allocator_free(counted_memory);
  if (failure_count > 0) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
