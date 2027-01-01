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
 * @file typed_unit_tests.c
 * @brief The tests of the functions that allocate an array of one type, a table or a text.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <test.h>
#include "../include/allocator.h"
#include "../include/allocator_arena.h"
#include "../include/allocator_counter.h"
#include "../include/allocator_counter_limits.h"
#include "../include/allocator_float.h"
#include "chosen_allocator.h"
#include "typed_unit_tests.h"

/**
 * The number of values in each array.
 */
#define VALUE_COUNT 5

/**
 * What each byte of the memory holds before the first block, so that a block that nobody set to 0
 * is noticed.
 */
#define OLD_BYTE 0xA5

/**
 * The memory of the tests, and a counter that knows the size of each block in it.
 */
struct typed_setup {

  /**
   * The memory.
   *
   * @var _Alignas(max_align_t) unsigned char memory[8192].
   */
  _Alignas(max_align_t) unsigned char memory[8192];

  /**
   * It cuts blocks out of the memory, with the bytes that are there.
   *
   * @var struct allocator_arena arena.
   */
  struct allocator_arena arena;

  /**
   * It stands in front of the arena.
   *
   * @var struct allocator_counter counter.
   */
  struct allocator_counter counter;
};

/**
 * Set all of it up, and let the program take its blocks from there. The arrays of each type get
 * memory of their own, because an array that was freed leaves other bytes behind.
 *
 * @param struct typed_setup *setup
 *   Receives all of it.
 *
 * @return bool
 *   True when it started.
 */
static bool start_setup(struct typed_setup *setup) {
  memset(setup->memory, OLD_BYTE, sizeof(setup->memory));
  bool is_started = (allocator_arena_start(&setup->arena, setup->memory, sizeof(setup->memory)) == ALLOCATOR_OK);
  struct allocator pieces = allocator_arena_functions(&setup->arena);
  is_started = is_started && allocator_counter_start_measuring(&setup->counter, &pieces) == ALLOCATOR_OK;
  struct allocator functions = allocator_counter_functions(&setup->counter);
  choose_allocator(&functions);
  return is_started;
}

/**
 * Tell whether each byte of a block has one value.
 *
 * @param const unsigned char *bytes
 *   The block.
 * @param size_t size
 *   Its bytes.
 * @param unsigned char expected
 *   The value.
 *
 * @return bool
 *   True when each one has it.
 */
static bool has_only(const unsigned char *bytes, size_t size, unsigned char expected) {
  for (size_t i = 0; i < size; i++) {
    if (bytes[i] != expected) {
      return false;
    }
  }
  return true;
}

/**
 * Look at a new array: its size, and the bytes in it. Then free it.
 *
 * @param const struct typed_setup *setup
 *   Where it comes from. No other block is in use.
 * @param void *block
 *   The array.
 * @param size_t size
 *   The bytes that it has to have.
 * @param unsigned char expected
 *   What each byte has to hold.
 * @param const char *name
 *   The function that gave it.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t check_array(const struct typed_setup *setup, void *block, size_t size, unsigned char expected, const char *name) {
  bool is_whole = block != NULL && allocator_counter_bytes(&setup->counter) == size;
  size_t failure_count = unit_test_report(name, "the block has room for the values, and for no more", is_whole);
  const char *what = (expected == 0) ? "every value is 0" : "nobody has set a value";
  bool is_right = is_whole && has_only(block, size, expected);
  failure_count += unit_test_report(name, what, is_right);
  allocator_free(block);
  return failure_count;
}

/**
 * Look at two requests that have to be refused, for no value and for more than fit into a size_t.
 *
 * @param const void *empty_block
 *   What the request for no value gave.
 * @param const void *large_block
 *   What the other one gave.
 * @param const char *name
 *   The function that was called.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t check_refused(const void *empty_block, const void *large_block, const char *name) {
  size_t failure_count = unit_test_report(name, "no values are refused", empty_block == NULL);
  return failure_count + unit_test_report(name, "a number whose bytes don't fit is refused", large_block == NULL);
}

/**
 * Allocate arrays of double.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_double(void) {
  static struct typed_setup setup;
  bool is_started = start_setup(&setup);
  if (!is_started) {
    return unit_test_report("arrays of double", "their memory is ready", false);
  }
  double *values = allocator_allocate_double(VALUE_COUNT);
  size_t failure_count = check_array(&setup, values, VALUE_COUNT * sizeof(double), OLD_BYTE, "allocator_allocate_double()");
  double *zeros = allocator_allocate_zeroed_double(VALUE_COUNT);
  failure_count += check_array(&setup, zeros, VALUE_COUNT * sizeof(double), 0, "allocator_allocate_zeroed_double()");
  const double *no_values = allocator_allocate_double(0);
  const double *too_many = allocator_allocate_double(SIZE_MAX / sizeof(double) + 2);
  failure_count += check_refused(no_values, too_many, "allocator_allocate_double()");
  no_values = allocator_allocate_zeroed_double(0);
  too_many = allocator_allocate_zeroed_double(SIZE_MAX / sizeof(double) + 2);
  return failure_count + check_refused(no_values, too_many, "allocator_allocate_zeroed_double()");
}

/**
 * Allocate arrays of size_t.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_size_t(void) {
  static struct typed_setup setup;
  bool is_started = start_setup(&setup);
  if (!is_started) {
    return unit_test_report("arrays of size_t", "their memory is ready", false);
  }
  size_t *values = allocator_allocate_size_t(VALUE_COUNT);
  size_t failure_count = check_array(&setup, values, VALUE_COUNT * sizeof(size_t), OLD_BYTE, "allocator_allocate_size_t()");
  size_t *zeros = allocator_allocate_zeroed_size_t(VALUE_COUNT);
  failure_count += check_array(&setup, zeros, VALUE_COUNT * sizeof(size_t), 0, "allocator_allocate_zeroed_size_t()");
  const size_t *no_values = allocator_allocate_size_t(0);
  const size_t *too_many = allocator_allocate_size_t(SIZE_MAX / sizeof(size_t) + 2);
  failure_count += check_refused(no_values, too_many, "allocator_allocate_size_t()");
  no_values = allocator_allocate_zeroed_size_t(0);
  too_many = allocator_allocate_zeroed_size_t(SIZE_MAX / sizeof(size_t) + 2);
  return failure_count + check_refused(no_values, too_many, "allocator_allocate_zeroed_size_t()");
}

/**
 * Allocate arrays of int.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_int(void) {
  static struct typed_setup setup;
  bool is_started = start_setup(&setup);
  if (!is_started) {
    return unit_test_report("arrays of int", "their memory is ready", false);
  }
  int *values = allocator_allocate_int(VALUE_COUNT);
  size_t failure_count = check_array(&setup, values, VALUE_COUNT * sizeof(int), OLD_BYTE, "allocator_allocate_int()");
  int *zeros = allocator_allocate_zeroed_int(VALUE_COUNT);
  failure_count += check_array(&setup, zeros, VALUE_COUNT * sizeof(int), 0, "allocator_allocate_zeroed_int()");
  const int *no_values = allocator_allocate_int(0);
  const int *too_many = allocator_allocate_int(SIZE_MAX / sizeof(int) + 2);
  failure_count += check_refused(no_values, too_many, "allocator_allocate_int()");
  no_values = allocator_allocate_zeroed_int(0);
  too_many = allocator_allocate_zeroed_int(SIZE_MAX / sizeof(int) + 2);
  return failure_count + check_refused(no_values, too_many, "allocator_allocate_zeroed_int()");
}

/**
 * Allocate arrays of char.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_char(void) {
  static struct typed_setup setup;
  bool is_started = start_setup(&setup);
  if (!is_started) {
    return unit_test_report("arrays of char", "their memory is ready", false);
  }
  char *values = allocator_allocate_char(VALUE_COUNT);
  size_t failure_count = check_array(&setup, values, VALUE_COUNT * sizeof(char), OLD_BYTE, "allocator_allocate_char()");
  char *zeros = allocator_allocate_zeroed_char(VALUE_COUNT);
  failure_count += check_array(&setup, zeros, VALUE_COUNT * sizeof(char), 0, "allocator_allocate_zeroed_char()");
  const char *no_values = allocator_allocate_char(0);
  const char *too_many = allocator_allocate_char(SIZE_MAX);
  failure_count += check_refused(no_values, too_many, "allocator_allocate_char()");
  no_values = allocator_allocate_zeroed_char(0);
  too_many = allocator_allocate_zeroed_char(SIZE_MAX);
  return failure_count + check_refused(no_values, too_many, "allocator_allocate_zeroed_char()");
}

/**
 * Allocate arrays of float.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_float(void) {
  static struct typed_setup setup;
  bool is_started = start_setup(&setup);
  if (!is_started) {
    return unit_test_report("arrays of float", "their memory is ready", false);
  }
  float *values = allocator_allocate_float(VALUE_COUNT);
  size_t failure_count = check_array(&setup, values, VALUE_COUNT * sizeof(float), OLD_BYTE, "allocator_allocate_float()");
  float *zeros = allocator_allocate_zeroed_float(VALUE_COUNT);
  failure_count += check_array(&setup, zeros, VALUE_COUNT * sizeof(float), 0, "allocator_allocate_zeroed_float()");
  const float *no_values = allocator_allocate_float(0);
  const float *too_many = allocator_allocate_float(SIZE_MAX / sizeof(float) + 2);
  failure_count += check_refused(no_values, too_many, "allocator_allocate_float()");
  no_values = allocator_allocate_zeroed_float(0);
  too_many = allocator_allocate_zeroed_float(SIZE_MAX / sizeof(float) + 2);
  return failure_count + check_refused(no_values, too_many, "allocator_allocate_zeroed_float()");
}

/**
 * Allocate tables of double. In the ones that are refused, a number is 0, or the product goes
 * round: to two values, which would fit.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_double_table(void) {
  static struct typed_setup setup;
  bool is_started = start_setup(&setup);
  if (!is_started) {
    return unit_test_report("tables of double", "their memory is ready", false);
  }
  double *values = allocator_allocate_double_table(3, 4);
  size_t failure_count = check_array(&setup, values, 12 * sizeof(double), OLD_BYTE, "allocator_allocate_double_table()");
  double *zeros = allocator_allocate_zeroed_double_table(3, 4);
  failure_count += check_array(&setup, zeros, 12 * sizeof(double), 0, "allocator_allocate_zeroed_double_table()");
  const double *no_rows = allocator_allocate_double_table(0, 4);
  const double *no_columns = allocator_allocate_double_table(3, 0);
  const double *too_many = allocator_allocate_double_table(SIZE_MAX / 2 + 2, 2);
  failure_count += check_refused(no_rows, too_many, "allocator_allocate_double_table()");
  failure_count += unit_test_report("allocator_allocate_double_table()", "no columns are refused", no_columns == NULL);
  no_rows = allocator_allocate_zeroed_double_table(0, 4);
  no_columns = allocator_allocate_zeroed_double_table(3, 0);
  too_many = allocator_allocate_zeroed_double_table(SIZE_MAX / 2 + 2, 2);
  failure_count += check_refused(no_rows, too_many, "allocator_allocate_zeroed_double_table()");
  return failure_count + unit_test_report("allocator_allocate_zeroed_double_table()", "no columns are refused", no_columns == NULL);
}

/**
 * Allocate tables of size_t. In the ones that are refused, a number is 0, or the product goes
 * round: to two values, which would fit.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_size_t_table(void) {
  static struct typed_setup setup;
  bool is_started = start_setup(&setup);
  if (!is_started) {
    return unit_test_report("tables of size_t", "their memory is ready", false);
  }
  size_t *values = allocator_allocate_size_t_table(3, 4);
  size_t failure_count = check_array(&setup, values, 12 * sizeof(size_t), OLD_BYTE, "allocator_allocate_size_t_table()");
  size_t *zeros = allocator_allocate_zeroed_size_t_table(3, 4);
  failure_count += check_array(&setup, zeros, 12 * sizeof(size_t), 0, "allocator_allocate_zeroed_size_t_table()");
  const size_t *no_rows = allocator_allocate_size_t_table(0, 4);
  const size_t *no_columns = allocator_allocate_size_t_table(3, 0);
  const size_t *too_many = allocator_allocate_size_t_table(SIZE_MAX / 2 + 2, 2);
  failure_count += check_refused(no_rows, too_many, "allocator_allocate_size_t_table()");
  failure_count += unit_test_report("allocator_allocate_size_t_table()", "no columns are refused", no_columns == NULL);
  no_rows = allocator_allocate_zeroed_size_t_table(0, 4);
  no_columns = allocator_allocate_zeroed_size_t_table(3, 0);
  too_many = allocator_allocate_zeroed_size_t_table(SIZE_MAX / 2 + 2, 2);
  failure_count += check_refused(no_rows, too_many, "allocator_allocate_zeroed_size_t_table()");
  return failure_count + unit_test_report("allocator_allocate_zeroed_size_t_table()", "no columns are refused", no_columns == NULL);
}

/**
 * Look at a new text: its size, its characters, which nobody has set, and the zero byte behind
 * them. Then free it.
 *
 * @param const struct typed_setup *setup
 *   Where it comes from. No other block is in use.
 * @param char *text
 *   The text.
 * @param size_t length
 *   The number of characters that it was asked for.
 * @param const char *name
 *   What is checked.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t check_text(const struct typed_setup *setup, char *text, size_t length, const char *name) {
  bool is_whole = text != NULL && allocator_counter_bytes(&setup->counter) == length + 1;
  size_t failure_count = unit_test_report(name, "there is room for the characters and one byte, and for no more", is_whole);
  bool is_right = is_whole && text[length] == '\0' && has_only((const unsigned char *)text, length, OLD_BYTE);
  failure_count += unit_test_report(name, "only the last byte is set, to 0", is_right);
  allocator_free(text);
  return failure_count;
}

/**
 * Allocate texts.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_text(void) {
  static struct typed_setup setup;
  bool is_started = start_setup(&setup);
  if (!is_started) {
    return unit_test_report("texts", "their memory is ready", false);
  }
  char *text = allocator_allocate_text(5);
  size_t failure_count = check_text(&setup, text, 5, "allocator_allocate_text(5)");
  is_started = start_setup(&setup); // The bytes are the old ones again.
  char *empty_text = allocator_allocate_text(0);
  failure_count += check_text(&setup, empty_text, 0, "allocator_allocate_text(0)");
  const char *longest_text = allocator_allocate_text(SIZE_MAX);
  const char *long_text = allocator_allocate_text(SIZE_MAX - 1);
  bool is_refused = is_started && longest_text == NULL && long_text == NULL;
  return failure_count + unit_test_report("allocator_allocate_text()", "a length that leaves no room for the last byte is refused", is_refused);
}

/** {@inheritdoc} */
size_t run_typed_unit_tests(void) {
  size_t failure_count = test_double();
  failure_count += test_size_t();
  failure_count += test_int();
  failure_count += test_char();
  failure_count += test_float();
  failure_count += test_double_table();
  failure_count += test_size_t_table();
  failure_count += test_text();
  choose_allocator(NULL);
  return failure_count;
}
