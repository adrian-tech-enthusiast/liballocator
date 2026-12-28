/**
 * @file thread_unit_tests.c
 * @brief Use every allocator that allows it on eight threads at once.
 */

#include <stdlib.h>
#include <threads.h>
#include <test.h>
#include "../include/allocator_counter.h"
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
 * @return int
 *   0 when the test passed; otherwise 1.
 */
static int test_malloc(void) {
  const struct allocator *plain = plain_allocator();
  size_t wrong_count = run_thread_calls(plain);
  return unit_test_report("malloc()", wrong_count == 0, "eight threads at once lose no byte");
}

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
  struct allocator functions = allocator_counter_functions(&counter);
  struct allocator expected_functions = allocator_counter_functions(&expected_counter);
  size_t wrong_count = run_calls_in_turn(&expected_functions);
  wrong_count += run_thread_calls(&functions);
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
 * Look for the counter of the program on another thread.
 *
 * @param void *argument
 *   The counter that the first thread found.
 *
 * @return int
 *   0 when it is the same one; otherwise 1.
 */
static int find_counter_of_program(void *argument) {
  const struct allocator_counter *counter = allocator_counter_of_program();
  return (counter == argument) ? 0 : 1;
}

/**
 * Ask for the counter of the program on eight threads.
 *
 * @return int
 *   0 when the test passed; otherwise 1.
 */
static int test_counter_of_program(void) {
  struct allocator_counter *counter = allocator_counter_of_program();
  void *arguments[THREAD_COUNT];
  for (size_t i = 0; i < THREAD_COUNT; i++) {
    arguments[i] = counter;
  }
  size_t failed_count = unit_test_run_threads(find_counter_of_program, arguments, THREAD_COUNT);
  return unit_test_report("the counter of the program", failed_count == 0, "eight threads find the same one");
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
  start_failures += allocator_strict_start(&strict, &counting, 20000);
  if (start_failures > 0) {
    return unit_test_report("the strict allocator", 0, "it starts");
  }
  struct allocator functions = allocator_strict_functions(&strict);
  size_t wrong_count = run_thread_calls(&functions);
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
  size_t wrong_count = run_thread_calls(&functions);
  size_t block_count = allocator_counter_blocks(&counter);
  int failure_count = unit_test_report("the stress allocator", wrong_count == 0, "eight threads at once lose no byte");
  failure_count += unit_test_report("the stress allocator", block_count == 0, "no block of eight threads is left at its source");
  return failure_count;
}

/**
 * Use an arena on eight threads, with a lock.
 *
 * @return int
 *   0 when the test passed; otherwise 1.
 */
static int test_locked_arena(void) {
  static unsigned char memory[ARENA_SIZE];
  struct allocator_arena arena;
  struct locked_arena locked;
  int start_status = allocator_arena_start(&arena, memory, sizeof(memory));
  int lock_status = mtx_init(&locked.lock, mtx_plain);
  if (start_status != 0 || lock_status != thrd_success) {
    return unit_test_report("an arena with a lock", 0, "it starts");
  }
  locked.arena = allocator_arena_functions(&arena);
  struct allocator functions = locked_arena_functions(&locked);
  size_t wrong_count = run_thread_calls(&functions);
  mtx_destroy(&locked.lock);
  return unit_test_report("an arena with a lock", wrong_count == 0, "eight threads at once lose no byte");
}

/** {@inheritdoc} */
int run_thread_unit_tests(void) {
  int failure_count = test_malloc();
  failure_count += test_counter();
  failure_count += test_counter_of_program();
  failure_count += test_strict();
  failure_count += test_stress();
  failure_count += test_locked_arena();
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
