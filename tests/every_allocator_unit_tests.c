#include <stdio.h>
#include <stdlib.h>
#include <test.h>
#include "../include/allocator.h"
#include "../include/allocator_arena.h"
#include "../include/allocator_counter.h"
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
  start_failures += allocator_counter_start(&arena_counter, &counted_functions);
  if (start_failures > 0) {
    return unit_test_report("the allocators", 0, "all of them start");
  }

  struct allocator counter_functions = allocator_counter_functions(&counter);
  struct allocator arena_functions = allocator_arena_functions(&arena);
  struct allocator arena_counter_functions = allocator_counter_functions(&arena_counter);
  int failure_count = test_allocator(plain, "malloc()");
  failure_count += test_allocator(&counter_functions, "the counter");
  failure_count += test_allocator(&arena_functions, "the arena");
  failure_count += test_allocator(&arena_counter_functions, "a counter on an arena");

  // Everything was freed, so each arena is one free piece again.
  size_t block_count = allocator_counter_blocks(&counter);
  size_t arena_block_count = allocator_counter_blocks(&arena_counter);
  void *largest = arena_functions.allocate(ARENA_SIZE - 16, &arena);
  void *counted_largest = counted_functions.allocate(ARENA_SIZE - 16, &counted_arena);
  failure_count += unit_test_report("the counter", block_count == 0, "no block is left");
  failure_count += unit_test_report("a counter on an arena", arena_block_count == 0, "no block is left");
  failure_count += unit_test_report("the arena", largest != NULL, "one block fills it at the end");
  failure_count += unit_test_report("the arena behind the counter", counted_largest != NULL, "one block fills it at the end");
  return failure_count;
}

/** {@inheritdoc} */
int run_every_allocator_unit_tests(void) {
  unsigned char *memory = allocator_allocate(ARENA_SIZE, 1);
  unsigned char *counted_memory = allocator_allocate(ARENA_SIZE, 1);
  int failure_count = 1;
  if (memory != NULL && counted_memory != NULL) {
    failure_count = test_all(memory, counted_memory);
  }
  allocator_free(memory);
  allocator_free(counted_memory);
  if (failure_count > 0) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
