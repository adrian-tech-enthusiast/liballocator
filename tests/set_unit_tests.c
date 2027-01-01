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
 * @file set_unit_tests.c
 * @brief The tests of allocator_set(), and of what an allocator is asked for.
 */

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <test.h>
#include "../include/allocator.h"
#include "chosen_allocator.h"
#include "set_unit_tests.h"

/**
 * An allocator that writes each call down.
 */
struct recorder {

  /**
   * How many calls there were.
   *
   * @var size_t call_count.
   */
  size_t call_count;

  /**
   * The function of the last call: 'a' for allocate, 'r' for resize and 'f'
   * for free. '-' for no call.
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
 * A call of a program, and what the allocator has to be asked for.
 */
struct call_case {

  /**
   * What is checked.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * What the program calls: 'a' for allocator_allocate(), 'z' for
   * allocator_allocate_zeroed(), 'r' for allocator_resize() and 'f' for allocator_free().
   *
   * @var char function.
   */
  char function;

  /**
   * True when it hands in a block; false for NULL, or when the function takes none.
   *
   * @var bool has_block.
   */
  bool has_block;

  /**
   * The number of items.
   *
   * @var size_t count.
   */
  size_t count;

  /**
   * The size of one item.
   *
   * @var size_t size.
   */
  size_t size;

  /**
   * The function that the allocator has to be asked for, as in the recorder.
   *
   * @var char asked_function.
   */
  char asked_function;

  /**
   * The size that it has to be asked for.
   *
   * @var size_t asked_size.
   */
  size_t asked_size;

  /**
   * True when the allocator has a block for the call; false when it gives NULL.
   *
   * @var bool has_answer.
   */
  bool has_answer;
};

/**
 * The calls. Where the library refuses one, the allocator would have a block: so the
 * program gets it when the library asks.
 */
static const struct call_case call_cases[] = {
  {"a block of 3 items of 4 bytes is one of 12 bytes", 'a', false, 3, 4, 'a', 12, true},
  {"with every byte 0, it is one of 12 bytes too", 'z', false, 3, 4, 'a', 12, true},
  {"5 items of 4 bytes for a block are 20 bytes", 'r', true, 5, 4, 'r', 20, true},
  {"a new size for NULL is a new block", 'r', false, 2, 4, 'a', 8, true},
  {"a block to free arrives", 'f', true, 0, 0, 'f', 0, false},
  {"a block of one byte less than SIZE_MAX", 'a', false, SIZE_MAX - 1, 1, 'a', SIZE_MAX - 1, false},
  {"the same block with every byte 0", 'z', false, 1, SIZE_MAX - 1, 'a', SIZE_MAX - 1, false},
  {"one byte less than SIZE_MAX for a block", 'r', true, 1, SIZE_MAX - 1, 'r', SIZE_MAX - 1, false},
  {"a product above SIZE_MAX", 'a', false, SIZE_MAX / 2 + 1, 2, '-', 0, true},
  {"SIZE_MAX items of one byte", 'a', false, SIZE_MAX, 1, '-', 0, true},
  {"a product above SIZE_MAX, with every byte 0", 'z', false, SIZE_MAX / 2 + 1, 2, '-', 0, true},
  {"SIZE_MAX items of one byte, with every byte 0", 'z', false, SIZE_MAX, 1, '-', 0, true},
  {"no items, with every byte 0", 'z', false, 0, 2, '-', 0, true},
  {"a product above SIZE_MAX for a block", 'r', true, SIZE_MAX / 2 + 1, 2, '-', 0, true},
  {"one item of SIZE_MAX bytes for a block", 'r', true, 1, SIZE_MAX, '-', 0, true},
  {"no items for a block", 'r', true, 0, 2, '-', 0, true},
  {"NULL to free", 'f', false, 0, 0, '-', 0, true},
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
static void* record_allocate(size_t size, void *context) {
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
static void* record_resize(void *block, size_t size, void *context) {
  struct recorder *recorder = context;
  recorder->call_count++;
  recorder->function = 'r';
  recorder->block = block;
  recorder->size = size;
  return recorder->answer;
}

/**
 * Write down that a block is to be freed, and change errno, as an allocator may.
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
  errno = EINVAL;
}

/**
 * Start a recorder, and let the library ask it for its blocks.
 *
 * @param struct recorder *recorder
 *   The recorder.
 * @param void *answer
 *   What its calls give back, or NULL.
 */
static void choose_recorder(struct recorder *recorder, void *answer) {
  recorder->call_count = 0;
  recorder->function = '-';
  recorder->block = NULL;
  recorder->size = 0;
  recorder->answer = answer;
  struct allocator recording = {record_allocate, record_resize, record_free, recorder};
  choose_allocator(&recording);
}

/**
 * Make one call of the table.
 *
 * @param const struct call_case *test
 *   The call.
 * @param void *block
 *   The block that it hands in, or NULL.
 *
 * @return void*
 *   What the program gets, or NULL.
 */
static void* make_call(const struct call_case *test, void *block) {
  switch (test->function) {
    case 'a':
      return allocator_allocate(test->count, test->size);
    case 'z':
      return allocator_allocate_zeroed(test->count, test->size);
    case 'r':
      return allocator_resize(block, test->count, test->size);
    default:
      allocator_free(block);
      return NULL;
  }
}

/**
 * Tell whether the recorder got the call that a program's call has to lead to.
 *
 * @param const struct recorder *recorder
 *   The recorder.
 * @param const struct call_case *test
 *   The call of the program.
 * @param const void *block
 *   The block that it handed in, or NULL.
 *
 * @return bool
 *   True when it did.
 */
static bool is_right_request(const struct recorder *recorder, const struct call_case *test, const void *block) {
  if (test->asked_function == '-') {
    return recorder->call_count == 0;
  }
  if (recorder->call_count != 1 || recorder->function != test->asked_function) {
    return false;
  }
  return recorder->block == block && recorder->size == test->asked_size;
}

/**
 * Make one call of the table, and compare what the allocator is asked for, and what the
 * program gets.
 *
 * @param const struct call_case *test
 *   The call.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_call(const struct call_case *test) {
  int item = 0;
  unsigned char room[32];
  struct recorder recorder;
  void *block = test->has_block ? &item : NULL;
  void *answer = test->has_answer ? room : NULL;
  choose_recorder(&recorder, answer);
  const void *result = make_call(test, block);
  choose_allocator(NULL);
  const void *expected_result = (test->asked_function != '-') ? answer : NULL;
  bool is_right = is_right_request(&recorder, test, block);
  size_t failure_count = unit_test_report("what the allocator is asked for", test->name, is_right);
  failure_count += unit_test_report("the program gets the allocator's block, or NULL", test->name, result == expected_result);
  return failure_count;
}

/**
 * Check what allocator_set() gives for an allocator.
 *
 * @param const struct allocator *allocator
 *   The allocator, or NULL.
 * @param enum allocator_status expected_status
 *   What the call has to give.
 * @param const char *name
 *   What is checked.
 *
 * @return size_t
 *   0 when it was so; otherwise 1.
 */
static size_t check_set(const struct allocator *allocator, enum allocator_status expected_status, const char *name) {
  enum allocator_status status = allocator_set(allocator);
  return unit_test_report("allocator_set()", name, status == expected_status);
}

/**
 * Try the allocators that are refused: each one lacks one thing.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_refused_allocators(void) {
  const struct allocator *own = chosen_allocator();
  struct allocator without_allocate = *own;
  without_allocate.allocate = NULL;
  struct allocator without_resize = *own;
  without_resize.resize = NULL;
  struct allocator without_release = *own;
  without_release.release = NULL;
  size_t failure_count = check_set(NULL, ALLOCATOR_BAD_ARGUMENT, "NULL is refused");
  failure_count += check_set(&without_allocate, ALLOCATOR_BAD_ARGUMENT, "one that can't allocate is refused");
  failure_count += check_set(&without_resize, ALLOCATOR_BAD_ARGUMENT, "one that can't resize is refused");
  failure_count += check_set(&without_release, ALLOCATOR_BAD_ARGUMENT, "one that can't free is refused");
  return failure_count;
}

/**
 * Set the allocator of the tests, after some that are refused.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_set(void) {
  struct allocator own = *chosen_allocator();

  // What was refused so far, and a request for nothing, close nothing.
  const void *nothing = allocator_allocate(0, 1);
  size_t failure_count = unit_test_report("allocator_allocate()", "no items are refused before an allocator is set", nothing == NULL);
  failure_count += check_set(&own, ALLOCATOR_OK, "a whole one is set after all that");
  failure_count += check_set(&own, ALLOCATOR_TOO_LATE, "a second one is refused");

  // The library has a copy, so this changes nothing: every later test needs it.
  own.allocate = NULL;
  return failure_count;
}

/**
 * Take a block with every byte 0 out of a larger one that is full of another value:
 * each of its bytes has to be 0, and the byte behind it stays.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_zeroed_block(void) {
  unsigned char bytes[7];
  struct recorder recorder;
  memset(bytes, 0xA5, sizeof(bytes));
  choose_recorder(&recorder, bytes);
  const void *plain = allocator_allocate(3, 2);
  size_t failure_count = unit_test_report("allocator_allocate()", "the bytes stay as the allocator gives them", plain == bytes && bytes[0] == 0xA5);
  const void *zeroed = allocator_allocate_zeroed(3, 2);
  choose_allocator(NULL);
  const unsigned char expected[7] = {0, 0, 0, 0, 0, 0, 0xA5};
  int difference = memcmp(bytes, expected, sizeof(bytes));
  failure_count += unit_test_report("allocator_allocate_zeroed()", "every byte is 0, and the one behind the block stays", zeroed == bytes && difference == 0);
  return failure_count;
}

/**
 * Free a block with an allocator that changes errno: the program finds it as it was.
 *
 * @return size_t
 *   0 when the test passed; otherwise 1.
 */
static size_t test_error_number(void) {
  int item = 0;
  struct recorder recorder;
  choose_recorder(&recorder, NULL);
  errno = ENOENT;
  allocator_free(&item);
  int error_number = errno;
  choose_allocator(NULL);
  return unit_test_report("allocator_free()", "errno stays, although the allocator changes it", recorder.call_count == 1 && error_number == ENOENT);
}

/**
 * Make each call of the table.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_calls(void) {
  size_t failure_count = 0;
  for (size_t i = 0; i < sizeof(call_cases) / sizeof(call_cases[0]); i++) {
    failure_count += test_call(&call_cases[i]);
  }
  return failure_count;
}

/** {@inheritdoc} */
size_t run_set_unit_tests(void) {
  size_t failure_count = test_refused_allocators();
  size_t set_failures = test_set();
  if (set_failures > 0) {
    return failure_count + set_failures; // The calls would go to malloc(), which takes no address of a variable.
  }
  failure_count += test_calls();
  failure_count += test_zeroed_block();
  failure_count += test_error_number();
  return failure_count;
}
