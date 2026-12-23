#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <test.h>
#include "../include/allocator.h"
#include "../include/allocator_counter.h"
#include "chosen_allocator.h"
#include "counter_unit_tests.h"

/**
 * The calls that a test of the failures makes.
 */
#define TRY_COUNT 5

/**
 * Which call has to fail, and what five calls then give.
 */
struct failure_case {

  /**
   * What is tested.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The function that sets the failure.
   *
   * @var void (*fail)(struct allocator_counter *counter, size_t call_number).
   */
  void (*fail)(struct allocator_counter *counter, size_t call_number);

  /**
   * The number it gets.
   *
   * @var size_t call_number.
   */
  size_t call_number;

  /**
   * One letter for each call: 'b' for a block, '-' for none.
   *
   * @var const char *expected.
   */
  const char *expected;
};

/**
 * The failures. They run on one counter, one after the other. So each one also
 * has to take the place of the last one.
 */
static const struct failure_case failure_cases[] = {
  {"the next call fails", allocator_counter_fail_once, 1, "-bbbb"},
  {"the third call fails", allocator_counter_fail_once, 3, "bb-bb"},
  {"the fifth call fails", allocator_counter_fail_once, 5, "bbbb-"},
  {"all calls fail", allocator_counter_fail_from, 1, "-----"},
  {"no call fails, after all did", allocator_counter_fail_once, 0, "bbbbb"},
  {"all calls fail from the third on", allocator_counter_fail_from, 3, "bb---"},
  {"no call fails from the number 0 on", allocator_counter_fail_from, 0, "bbbbb"},
  {"the last number there is", allocator_counter_fail_from, SIZE_MAX, "bbbbb"},
  {"the last number there is, once", allocator_counter_fail_once, SIZE_MAX, "bbbbb"},
};

/**
 * Check both counts.
 *
 * @param const struct allocator_counter *counter
 *   The counter.
 * @param size_t block_count
 *   The blocks that have to be in use.
 * @param size_t call_count
 *   The calls that there have to be.
 * @param const char *name
 *   What is checked.
 *
 * @return int
 *   0 when both are right; otherwise 1.
 */
static int check_counts(const struct allocator_counter *counter, size_t block_count, size_t call_count, const char *name) {
  size_t blocks = allocator_counter_blocks(counter);
  size_t calls = allocator_counter_calls(counter);
  return unit_test_report("the counts", blocks == block_count && calls == call_count, name);
}

/**
 * Start counters that are refused: each one lacks one thing.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_start(void) {
  struct allocator_counter counter;
  const struct allocator *plain = plain_allocator();
  struct allocator without_allocate = *plain;
  without_allocate.allocate = NULL;
  struct allocator without_resize = *plain;
  without_resize.resize = NULL;
  struct allocator without_release = *plain;
  without_release.release = NULL;
  int counter_status = allocator_counter_start(NULL, plain);
  int allocate_status = allocator_counter_start(&counter, &without_allocate);
  int resize_status = allocator_counter_start(&counter, &without_resize);
  int free_status = allocator_counter_start(&counter, &without_release);
  int failure_count = unit_test_report("allocator_counter_start()", counter_status == 1, "no counter is refused");
  failure_count += unit_test_report("allocator_counter_start()", allocate_status == 1, "a source that can't allocate is refused");
  failure_count += unit_test_report("allocator_counter_start()", resize_status == 1, "a source that can't resize is refused");
  failure_count += unit_test_report("allocator_counter_start()", free_status == 1, "a source that can't free is refused");
  return failure_count;
}

/**
 * Count blocks and calls.
 *
 * @param struct allocator_counter *counter
 *   A counter that was just started, and is chosen.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_counts(struct allocator_counter *counter) {
  int failure_count = check_counts(counter, 0, 0, "nothing at the start");
  void *first = allocator_allocate(1, 1);
  void *second = allocator_allocate(1, 1);
  failure_count += check_counts(counter, 2, 2, "two blocks with two calls");
  void *resized = allocator_resize(second, 100, 1);
  failure_count += check_counts(counter, 2, 3, "a new size is a call, and no new block");
  allocator_allocate(0, 1);
  failure_count += check_counts(counter, 2, 3, "a size that is refused is no call");
  allocator_free(first);
  failure_count += check_counts(counter, 1, 3, "one block less, and no call");
  allocator_free(resized);
  allocator_free(NULL);
  failure_count += check_counts(counter, 0, 3, "no block, and NULL isn't one");
  return failure_count;
}

/**
 * Make each call of the table fail.
 *
 * @param struct allocator_counter *counter
 *   The counter, which is chosen and has no block.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_failures(struct allocator_counter *counter) {
  int failure_count = 0;
  size_t case_count = sizeof(failure_cases) / sizeof(failure_cases[0]);
  for (size_t i = 0; i < case_count; i++) {
    const struct failure_case *test = &failure_cases[i];
    char results[TRY_COUNT + 1] = "bbbbb";
    test->fail(counter, test->call_number);
    for (int try_index = 0; try_index < TRY_COUNT; try_index++) {
      void *block = allocator_allocate(8, 1);
      if (block == NULL) {
        results[try_index] = '-';
      }
      allocator_free(block);
    }
    int difference = strcmp(results, test->expected);
    failure_count += unit_test_report("which calls fail", difference == 0, test->name);
  }

  // The last way to end it.
  allocator_counter_fail_from(counter, 1);
  allocator_counter_fail_none(counter);
  void *block = allocator_allocate(8, 1);
  failure_count += unit_test_report("allocator_counter_fail_none()", block != NULL, "no call fails any more");
  allocator_free(block);
  return failure_count;
}

/**
 * Let a new size fail.
 *
 * @param struct allocator_counter *counter
 *   A counter that was just started, and is chosen.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_failing_resize(struct allocator_counter *counter) {
  char *text = allocator_allocate(4, 1);
  if (text == NULL) {
    return unit_test_report("a new size that fails", 0, "a block to resize");
  }
  memcpy(text, "abc", 4);
  allocator_counter_fail_once(counter, 1);
  char *refused = allocator_resize(text, 1000, 1);
  int difference = strcmp(text, "abc");
  int failure_count = unit_test_report("a new size that fails", refused == NULL, "the caller gets NULL");
  failure_count += unit_test_report("a new size that fails", difference == 0, "the old block is as it was");
  failure_count += check_counts(counter, 1, 2, "the call counts, and the block is still in use");
  allocator_free(text);
  return failure_count;
}

/**
 * Allocate three blocks as a program does: when one is missing, free the others
 * and say so.
 *
 * @return int
 *   0 when there were three; otherwise 1.
 */
static int use_three_blocks(void) {
  void *blocks[3] = {NULL, NULL, NULL};
  int status = 0;
  for (int i = 0; i < 3 && status == 0; i++) {
    blocks[i] = allocator_allocate(10, 1);
    if (blocks[i] == NULL) {
      status = 1;
    }
  }
  for (int i = 0; i < 3; i++) {
    allocator_free(blocks[i]);
  }
  return status;
}

/**
 * Let each of three allocations fail in turn.
 *
 * @param struct allocator_counter *counter
 *   The counter, which is chosen and has no block.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_each_in_turn(struct allocator_counter *counter) {
  static const char *names[] = {"the first of three calls", "the second one", "the third one"};
  int failure_count = 0;
  for (size_t i = 0; i < 3; i++) {
    allocator_counter_fail_once(counter, i + 1);
    int once_status = use_three_blocks();
    allocator_counter_fail_from(counter, i + 1);
    int from_status = use_three_blocks();
    size_t block_count = allocator_counter_blocks(counter);
    int is_right = once_status == 1 && from_status == 1 && block_count == 0;
    failure_count += unit_test_report("a failure is reported, and no block is left", is_right, names[i]);
  }
  allocator_counter_fail_once(counter, 4);
  int status = use_three_blocks();
  failure_count += unit_test_report("no failure", status == 0, "the fourth of three calls");
  return failure_count;
}

/**
 * Put a counter on another one, which has no memory at first, and then has.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_failing_source(void) {
  struct allocator_counter source;
  struct allocator_counter counter;
  const struct allocator *plain = plain_allocator();
  int source_status = allocator_counter_start(&source, plain);
  struct allocator source_functions = allocator_counter_functions(&source);
  int counter_status = allocator_counter_start(&counter, &source_functions);
  if (source_status != 0 || counter_status != 0) {
    return unit_test_report("a source without memory", 0, "both counters start");
  }
  struct allocator functions = allocator_counter_functions(&counter);
  choose_allocator(&functions);
  allocator_counter_fail_once(&source, 1);
  void *missing = allocator_allocate(1, 1);
  int failure_count = unit_test_report("a source without memory", missing == NULL, "the caller gets NULL");
  failure_count += check_counts(&counter, 0, 1, "a block that isn't there doesn't count");
  failure_count += check_counts(&source, 0, 1, "the source was asked");

  // Each call has to reach the source with the source's own context.
  void *block = allocator_allocate(1, 1);
  void *resized = allocator_resize(block, 2, 1);
  failure_count += check_counts(&source, 1, 3, "the source has the block, after a new size too");
  allocator_free(resized);
  choose_allocator(NULL);
  failure_count += check_counts(&source, 0, 3, "the source gets the block back");
  failure_count += check_counts(&counter, 0, 3, "and the counter in front has none left");
  return failure_count;
}

/** {@inheritdoc} */
int run_counter_unit_tests(void) {
  int failure_count = test_start();
  failure_count += test_failing_source();
  struct allocator_counter counter;
  struct allocator_counter resize_counter;
  const struct allocator *plain = plain_allocator();
  int start_status = allocator_counter_start(&counter, plain);
  int resize_start_status = allocator_counter_start(&resize_counter, plain);
  failure_count += unit_test_report("allocator_counter_start()", start_status == 0 && resize_start_status == 0, "a whole source is taken");
  if (failure_count > 0) {
    return EXIT_FAILURE;
  }
  struct allocator functions = allocator_counter_functions(&counter);
  choose_allocator(&functions);
  failure_count += test_counts(&counter);
  failure_count += test_failures(&counter);
  failure_count += test_each_in_turn(&counter);
  functions = allocator_counter_functions(&resize_counter);
  choose_allocator(&functions);
  failure_count += test_failing_resize(&resize_counter);
  choose_allocator(NULL);
  if (failure_count > 0) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
