#include <stdlib.h>
#include <test.h>
#include "../include/allocator.h"
#include "../include/allocator_counter.h"
#include "../include/allocator_strict.h"
#include "../include/allocator_stress.h"
#include "chosen_allocator.h"
#include "locked_arena.h"
#include "thread_calls.h"
#include "thread_unit_tests.h"

/**
 * The array of the arena, with room for the blocks of all threads.
 */
#define ARENA_SIZE 400000

/**
 * Count the calls of eight threads. The same calls on one thread say how many
 * there have to be.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_counter(void) {
  struct allocator_counter counter;
  struct allocator_counter expected_counter;
  const struct allocator *plain = plain_allocator();
  int start_failures = allocator_counter_start_measuring(&counter, plain);
  start_failures += allocator_counter_start(&expected_counter, plain);
  if (start_failures > 0) {
    return unit_test_report("the counter", 0, "two of them start");
  }
  struct allocator functions = allocator_counter_functions(&expected_counter);
  choose_allocator(&functions);
  size_t wrong_count = run_calls_in_turn();
  functions = allocator_counter_functions(&counter);
  choose_allocator(&functions);
  wrong_count += run_thread_calls();
  choose_allocator(NULL);

  size_t call_count = allocator_counter_calls(&counter);
  size_t expected_call_count = allocator_counter_calls(&expected_counter);
  size_t block_count = allocator_counter_blocks(&counter);
  size_t bytes = allocator_counter_bytes(&counter);
  int failure_count = unit_test_report("the counter", wrong_count == 0, "eight threads at once lose no byte");
  failure_count += unit_test_report("the counter", call_count == expected_call_count, "it counts every call of eight threads");
  failure_count += unit_test_report("the counter", block_count == 0 && bytes == 0, "no block of eight threads is left, and no byte");
  return failure_count;
}

/**
 * Use the strict allocator on eight threads.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_strict(void) {
  struct allocator_counter counter;
  struct allocator_strict strict;
  const struct allocator *plain = plain_allocator();
  int start_failures = allocator_counter_start(&counter, plain);
  struct allocator counting = allocator_counter_functions(&counter);
  start_failures += allocator_strict_start(&strict, &counting, 20000, NULL, NULL);
  if (start_failures > 0) {
    return unit_test_report("the strict allocator", 0, "it starts");
  }
  struct allocator functions = allocator_strict_functions(&strict);
  choose_allocator(&functions);
  size_t wrong_count = run_thread_calls();
  choose_allocator(NULL);
  size_t mistake_count = allocator_strict_finish(&strict);
  size_t block_count = allocator_counter_blocks(&counter);
  int failure_count = unit_test_report("the strict allocator", wrong_count == 0, "eight threads at once lose no byte");
  failure_count += unit_test_report("the strict allocator", mistake_count == 0, "eight right threads make no mistake");
  failure_count += unit_test_report("the strict allocator", block_count == 0, "no block of eight threads is left at its source");
  return failure_count;
}

/**
 * Let eight threads use one stress allocator at once, outside of a run.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_stress(void) {
  struct allocator_counter counter;
  struct allocator_stress stress;
  const struct allocator *plain = plain_allocator();
  int start_failures = allocator_counter_start(&counter, plain);
  struct allocator counting = allocator_counter_functions(&counter);
  start_failures += allocator_stress_start(&stress, &counting);
  if (start_failures > 0) {
    return unit_test_report("the stress allocator", 0, "it starts");
  }
  struct allocator functions = allocator_stress_functions(&stress);
  choose_allocator(&functions);
  size_t wrong_count = run_thread_calls();
  choose_allocator(NULL);
  size_t block_count = allocator_counter_blocks(&counter);
  int failure_count = unit_test_report("the stress allocator", wrong_count == 0, "eight threads at once lose no byte");
  failure_count += unit_test_report("the stress allocator", block_count == 0, "no block of eight threads is left at its source");
  return failure_count;
}

/**
 * Use an arena on eight threads, with a lock.
 *
 * @param unsigned char *memory
 *   Its array.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_locked_arena(unsigned char *memory) {
  struct allocator_arena arena;
  struct locked_arena locked;
  int start_status = allocator_arena_start(&arena, memory, ARENA_SIZE);
  int lock_status = mtx_init(&locked.lock, mtx_plain);
  if (start_status != 0 || lock_status != thrd_success) {
    return unit_test_report("an arena with a lock", 0, "it starts");
  }
  locked.arena = allocator_arena_functions(&arena);
  struct allocator functions = locked_arena_functions(&locked);
  choose_allocator(&functions);
  size_t wrong_count = run_thread_calls();
  choose_allocator(NULL);
  mtx_destroy(&locked.lock);
  return unit_test_report("an arena with a lock", wrong_count == 0, "eight threads at once lose no byte");
}

/** {@inheritdoc} */
int run_thread_unit_tests(void) {
  size_t wrong_count = run_thread_calls();
  int failure_count = unit_test_report("malloc()", wrong_count == 0, "eight threads at once lose no byte");
  failure_count += test_counter();
  failure_count += test_strict();
  failure_count += test_stress();
  unsigned char *memory = allocator_allocate(ARENA_SIZE, 1);
  if (memory == NULL) {
    return EXIT_FAILURE;
  }
  failure_count += test_locked_arena(memory);
  allocator_free(memory);
  if (failure_count > 0) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
