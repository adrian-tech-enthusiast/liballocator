#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <test.h>
#include "../include/allocator.h"
#include "chosen_allocator.h"
#include "set_unit_tests.h"

/**
 * One call of a function of the recorder.
 */
struct recorder {

  /**
   * How many calls there were.
   *
   * @var int call_count.
   */
  int call_count;

  /**
   * The function of the last call: 'a' for allocate, 'r' for resize and 'f'
   * for free.
   *
   * @var char function.
   */
  char function;

  /**
   * The block that the last call got, or NULL.
   *
   * @var void *block.
   */
  void *block;

  /**
   * The size that the last call got, or 0.
   *
   * @var size_t size.
   */
  size_t size;

  /**
   * What the calls give back.
   *
   * @var void *answer.
   */
  void *answer;
};

/**
 * Write a request for a block down.
 *
 * @param size_t size
 *   The size in bytes.
 * @param void *context
 *   The recorder.
 *
 * @return void*
 *   The recorder's answer.
 */
static void *record_allocate(size_t size, void *context) {
  struct recorder *recorder = context;
  recorder->call_count++;
  recorder->function = 'a';
  recorder->block = NULL;
  recorder->size = size;
  return recorder->answer;
}

/**
 * Write a request for another size down.
 *
 * @param void *block
 *   The block.
 * @param size_t size
 *   The new size in bytes.
 * @param void *context
 *   The recorder.
 *
 * @return void*
 *   The recorder's answer.
 */
static void *record_resize(void *block, size_t size, void *context) {
  struct recorder *recorder = context;
  recorder->call_count++;
  recorder->function = 'r';
  recorder->block = block;
  recorder->size = size;
  return recorder->answer;
}

/**
 * Write down that a block is to be freed.
 *
 * @param void *block
 *   The block.
 * @param void *context
 *   The recorder.
 */
static void record_free(void *block, void *context) {
  struct recorder *recorder = context;
  recorder->call_count++;
  recorder->function = 'f';
  recorder->block = block;
  recorder->size = 0;
}

/**
 * Check that one more call arrived, and was the expected one.
 *
 * @param struct recorder *recorder
 *   The recorder. Its count of calls starts again.
 * @param char function
 *   The function that has to be called.
 * @param const void *block
 *   The block that it has to get.
 * @param size_t size
 *   The size that it has to get.
 * @param const char *name
 *   What is checked.
 *
 * @return int
 *   0 when it was so; otherwise 1.
 */
static int check_call(struct recorder *recorder, char function, const void *block, size_t size, const char *name) {
  int is_one_call = recorder->call_count == 1 && recorder->function == function;
  int has_arguments = recorder->block == block && recorder->size == size;
  recorder->call_count = 0;
  return unit_test_report("what the allocator is asked for", is_one_call && has_arguments, name);
}

/**
 * Check what allocator_set() gives for an allocator.
 *
 * @param const struct allocator *allocator
 *   The allocator, or NULL.
 * @param int expected_status
 *   0 when it has to be set, or 1 when it has to be refused.
 * @param const char *name
 *   What is checked.
 *
 * @return int
 *   0 when it was so; otherwise 1.
 */
static int check_set(const struct allocator *allocator, int expected_status, const char *name) {
  int status = allocator_set(allocator);
  return unit_test_report("allocator_set()", status == expected_status, name);
}

/**
 * Try the allocators that are refused, and then set the one of the tests.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_set(void) {
  // Each one lacks one thing.
  struct allocator own = *chosen_allocator();
  struct allocator without_allocate = own;
  without_allocate.allocate = NULL;
  struct allocator without_resize = own;
  without_resize.resize = NULL;
  struct allocator without_release = own;
  without_release.release = NULL;
  int failure_count = check_set(NULL, 1, "NULL is refused");
  failure_count += check_set(&without_allocate, 1, "one that can't allocate is refused");
  failure_count += check_set(&without_resize, 1, "one that can't resize is refused");
  failure_count += check_set(&without_release, 1, "one that can't free is refused");

  // What was refused so far, and a request for nothing, close nothing.
  void *nothing = allocator_allocate(0, 1);
  failure_count += unit_test_report("allocator_allocate()", nothing == NULL, "no items are refused before an allocator is set");
  failure_count += check_set(&own, 0, "a whole one is set after all that");
  failure_count += check_set(&own, 1, "a second one is refused");

  // The library has a copy, so this changes nothing: every later test needs it.
  own = without_allocate;
  return failure_count;
}

/**
 * Take a block with every byte 0 out of a larger one that is full of another value:
 * each of its bytes has to be 0, and the byte behind it stays.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_zeroed_block(void) {
  unsigned char bytes[7];
  memset(bytes, 0xA5, sizeof(bytes));
  struct recorder recorder = {.answer = bytes};
  struct allocator recording = {record_allocate, record_resize, record_free, &recorder};
  choose_allocator(&recording);
  void *plain = allocator_allocate(3, 2);
  int failure_count = check_call(&recorder, 'a', NULL, 6, "3 items of 2 bytes are 6 bytes");
  failure_count += unit_test_report("allocator_allocate()", plain == bytes && bytes[0] == 0xA5, "the bytes stay as the allocator gives them");

  void *zeroed = allocator_allocate_zeroed(3, 2);
  failure_count += check_call(&recorder, 'a', NULL, 6, "with every byte 0, they are 6 bytes too, asked for once");
  const unsigned char expected[7] = {0, 0, 0, 0, 0, 0, 0xA5};
  int is_right = memcmp(bytes, expected, sizeof(bytes)) == 0;
  failure_count += unit_test_report("allocator_allocate_zeroed()", zeroed == bytes && is_right, "every byte is 0, and the one behind the block stays");
  choose_allocator(NULL);
  return failure_count;
}

/**
 * Look at what an allocator is asked for.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_calls(void) {
  int item = 0;
  int other_item = 0;
  struct recorder recorder = {.answer = &item};
  struct allocator recording = {record_allocate, record_resize, record_free, &recorder};
  choose_allocator(&recording);

  void *block = allocator_allocate(3, 4);
  int failure_count = check_call(&recorder, 'a', NULL, 12, "a block of 3 items of 4 bytes is one of 12 bytes");
  recorder.answer = &other_item;
  void *resized = allocator_resize(block, 5, 4);
  failure_count += check_call(&recorder, 'r', &item, 20, "5 items of 4 bytes for the same block are 20 bytes");
  void *first = allocator_resize(NULL, 2, 4);
  failure_count += check_call(&recorder, 'a', NULL, 8, "a new size for NULL is a new block");
  allocator_free(&item);
  failure_count += check_call(&recorder, 'f', &item, 0, "a block to free arrives");
  failure_count += unit_test_report("allocator_allocate()", block == &item, "the caller gets the allocator's block");
  failure_count += unit_test_report("allocator_resize()", resized == &other_item, "the caller gets the new address");
  failure_count += unit_test_report("allocator_resize(NULL)", first == &other_item, "the caller gets the new block");

  // The largest product is asked for.
  recorder.answer = NULL;
  void *largest = allocator_allocate(SIZE_MAX - 1, 1);
  failure_count += check_call(&recorder, 'a', NULL, SIZE_MAX - 1, "a block of one byte less than SIZE_MAX");
  void *resized_largest = allocator_resize(&item, 1, SIZE_MAX - 1);
  failure_count += check_call(&recorder, 'r', &item, SIZE_MAX - 1, "one byte less than SIZE_MAX for the same block");
  failure_count += unit_test_report("allocator_allocate()", largest == NULL, "the caller gets NULL when there is no block");
  failure_count += unit_test_report("allocator_resize()", resized_largest == NULL, "the caller gets NULL when there is no block");

  void *no_zeroed = allocator_allocate_zeroed(1, SIZE_MAX - 1);
  failure_count += check_call(&recorder, 'a', NULL, SIZE_MAX - 1, "the same block with every byte 0");
  failure_count += unit_test_report("allocator_allocate_zeroed()", no_zeroed == NULL, "the caller gets NULL when there is no block");

  // What is refused never arrives.
  allocator_allocate(SIZE_MAX / 2 + 1, 2);
  allocator_allocate_zeroed(SIZE_MAX / 2 + 1, 2);
  allocator_allocate_zeroed(SIZE_MAX, 1);
  allocator_allocate_zeroed(0, 2);
  allocator_resize(&item, SIZE_MAX / 2 + 1, 2);
  allocator_allocate(SIZE_MAX, 1);
  allocator_resize(&item, 1, SIZE_MAX);
  allocator_resize(&item, 0, 2);
  allocator_free(NULL);
  failure_count += unit_test_report("what the allocator is asked for", recorder.call_count == 0, "never a wrong size, or NULL to free");
  choose_allocator(NULL);
  return failure_count;
}

/** {@inheritdoc} */
int run_set_unit_tests(void) {
  int failure_count = test_set();
  failure_count += test_calls();
  failure_count += test_zeroed_block();
  if (failure_count > 0) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
