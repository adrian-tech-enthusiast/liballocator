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
 * @file allocator_unit_tests.c
 * @brief The tests of the three functions that give, resize and free blocks.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <test.h>
#include "../include/allocator.h"
#include "../include/allocator_size.h"
#include "allocator_unit_tests.h"

/**
 * The numbers in the blocks of these tests.
 */
#define NUMBER_COUNT 100

/**
 * The room for what a line says of a function.
 */
#define SUBJECT_SIZE 128

/**
 * One size of a block, and whether the library takes it.
 */
struct size_case {

  /**
   * What is special about the size.
   *
   * @var const char *name.
   */
  const char *name;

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
   * True when there has to be a block.
   *
   * @var bool is_accepted.
   */
  bool is_accepted;
};

/**
 * The sizes. Without the check, each product that is too large would wrap
 * around to 0, 2 or 8 bytes, and there would be a block.
 */
static const struct size_case size_cases[] = {
  {"one byte", 1, 1, true},
  {"no items", 0, 1, false},
  {"items of no size", 1, 0, false},
  {"no items of no size", 0, 0, false},
  {"a product one above SIZE_MAX", SIZE_MAX / 2 + 1, 2, false},
  {"the same, the other way around", 2, SIZE_MAX / 2 + 1, false},
  {"a product a little larger", SIZE_MAX / 2 + 2, 2, false},
  {"a product far above SIZE_MAX", SIZE_MAX / 8 + 2, 8, false},
  {"a product of exactly SIZE_MAX", SIZE_MAX / 3, 3, false},
  {"SIZE_MAX items of one byte", SIZE_MAX, 1, false},
  {"one item of SIZE_MAX bytes", 1, SIZE_MAX, false},
};

/**
 * Write the numbers from 0 on into a block.
 *
 * @param int *numbers
 *   The block.
 * @param size_t count
 *   How many numbers it holds.
 */
static void write_numbers(int *numbers, size_t count) {
  for (size_t i = 0; i < count; i++) {
    numbers[i] = (int)i;
  }
}

/**
 * Tell whether a block still holds what write_numbers() wrote.
 *
 * @param const int *numbers
 *   The block.
 * @param size_t count
 *   How many numbers to compare.
 *
 * @return bool
 *   True when all of them are right.
 */
static bool has_numbers(const int *numbers, size_t count) {
  for (size_t i = 0; i < count; i++) {
    if (numbers[i] != (int)i) {
      return false;
    }
  }
  return true;
}

/**
 * Create a block with the numbers of these tests in it.
 *
 * @return int*
 *   The block, or NULL.
 */
static int* create_numbers(void) {
  int *numbers = allocator_allocate(NUMBER_COUNT, sizeof(*numbers));
  if (numbers != NULL) {
    write_numbers(numbers, NUMBER_COUNT);
  }
  return numbers;
}

/**
 * Report a check, and say which allocator gave the blocks.
 *
 * @param const char *allocator_name
 *   Where the blocks come from.
 * @param const char *function
 *   The function that is checked.
 * @param bool has_passed
 *   True when the check passed; otherwise false.
 * @param const char *name
 *   Which check it was.
 *
 * @return size_t
 *   0 when the check passed; otherwise 1.
 */
static size_t report_on(const char *allocator_name, const char *function, bool has_passed, const char *name) {
  char subject[SUBJECT_SIZE];
  (void)snprintf(subject, sizeof(subject), "%s, %s", allocator_name, function); // The names are short.
  return unit_test_report(subject, name, has_passed);
}

/**
 * Ask for a block of each size, with each function that gives one.
 *
 * @param const char *allocator_name
 *   Where the blocks come from.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_sizes(const char *allocator_name) {
  size_t failure_count = 0;
  size_t case_count = sizeof(size_cases) / sizeof(size_cases[0]);
  for (size_t i = 0; i < case_count; i++) {
    const struct size_case *test = &size_cases[i];
    void *allocated = allocator_allocate(test->count, test->size);
    void *zeroed = allocator_allocate_zeroed(test->count, test->size);
    void *resized = allocator_resize(NULL, test->count, test->size);
    failure_count += report_on(allocator_name, "allocator_allocate()", (allocated != NULL) == test->is_accepted, test->name);
    failure_count += report_on(allocator_name, "allocator_allocate_zeroed()", (zeroed != NULL) == test->is_accepted, test->name);
    failure_count += report_on(allocator_name, "allocator_resize(NULL)", (resized != NULL) == test->is_accepted, test->name);
    allocator_free(allocated);
    allocator_free(zeroed);
    allocator_free(resized);
  }
  return failure_count;
}

/**
 * Use a block to its last byte. ASan and Valgrind see one that is too short.
 *
 * @param const char *allocator_name
 *   Where the blocks come from.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_allocate(const char *allocator_name) {
  int *numbers = create_numbers();
  if (numbers == NULL) {
    return report_on(allocator_name, "allocator_allocate()", false, "a block for 100 numbers");
  }
  bool is_right = has_numbers(numbers, NUMBER_COUNT);
  bool is_aligned = ((uintptr_t)numbers % _Alignof(max_align_t) == 0);
  allocator_free(numbers);
  size_t failure_count = report_on(allocator_name, "allocator_allocate()", is_right, "a block for 100 numbers holds them");
  failure_count += report_on(allocator_name, "allocator_allocate()", is_aligned, "a block is aligned for every type");
  return failure_count;
}

/**
 * Take a block with every byte 0 right after another one was full and was freed: many
 * allocators give the same bytes again.
 *
 * @param const char *allocator_name
 *   Where the blocks come from.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_allocate_zeroed(const char *allocator_name) {
  int *numbers = NULL;
  size_t byte_count = NUMBER_COUNT * sizeof(*numbers);
  unsigned char *used = allocator_allocate(byte_count, 1);
  if (used == NULL) {
    return report_on(allocator_name, "allocator_allocate_zeroed()", false, "a block to use before");
  }
  memset(used, 0xA5, byte_count);
  allocator_free(used);
  numbers = allocator_allocate_zeroed(NUMBER_COUNT, sizeof(*numbers));
  if (numbers == NULL) {
    return report_on(allocator_name, "allocator_allocate_zeroed()", false, "a block for 100 numbers");
  }
  const unsigned char *bytes = (const unsigned char *)numbers;
  size_t zero_count = 0;
  while (zero_count < byte_count && bytes[zero_count] == 0) {
    zero_count++;
  }
  allocator_free(numbers);
  return report_on(allocator_name, "allocator_allocate_zeroed()", zero_count == byte_count, "every byte of 100 numbers is 0");
}

/**
 * Ask for sizes that are refused: the block stays as it was.
 *
 * @param const char *allocator_name
 *   Where the blocks come from.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_refused_sizes(const char *allocator_name) {
  int *numbers = create_numbers();
  if (numbers == NULL) {
    return report_on(allocator_name, "allocator_resize()", false, "a block for sizes that are refused");
  }
  const void *empty = allocator_resize(numbers, 0, sizeof(*numbers));
  const void *too_large = allocator_resize(numbers, SIZE_MAX / 2 + 2, 2);
  bool is_unchanged = has_numbers(numbers, NUMBER_COUNT);
  allocator_free(numbers);
  size_t failure_count = report_on(allocator_name, "allocator_resize()", empty == NULL, "no items are refused");
  failure_count += report_on(allocator_name, "allocator_resize()", too_large == NULL, "a product that is too large is refused");
  failure_count += report_on(allocator_name, "allocator_resize()", is_unchanged, "the block is as it was after both");
  return failure_count;
}

/**
 * Make a block ten times as large, and fill it to its last byte.
 *
 * @param const char *allocator_name
 *   Where the blocks come from.
 *
 * @return size_t
 *   0 when the test passed; otherwise 1.
 */
static size_t test_larger_block(const char *allocator_name) {
  int *numbers = create_numbers();
  int *larger = allocator_resize(numbers, 10 * NUMBER_COUNT, sizeof(*numbers));
  if (numbers == NULL || larger == NULL) {
    allocator_free(numbers);
    return report_on(allocator_name, "allocator_resize()", false, "a larger block");
  }
  bool has_kept_all = has_numbers(larger, NUMBER_COUNT);
  write_numbers(larger, 10 * NUMBER_COUNT);
  allocator_free(larger);
  return report_on(allocator_name, "allocator_resize()", has_kept_all, "a larger block keeps its numbers");
}

/**
 * Make a block smaller.
 *
 * @param const char *allocator_name
 *   Where the blocks come from.
 *
 * @return size_t
 *   0 when the test passed; otherwise 1.
 */
static size_t test_smaller_block(const char *allocator_name) {
  int *numbers = create_numbers();
  int *smaller = allocator_resize(numbers, 5, sizeof(*numbers));
  if (numbers == NULL || smaller == NULL) {
    allocator_free(numbers);
    return report_on(allocator_name, "allocator_resize()", false, "a smaller block");
  }
  bool has_kept_first = has_numbers(smaller, 5);
  allocator_free(smaller);
  return report_on(allocator_name, "allocator_resize()", has_kept_first, "a smaller block keeps the first ones");
}

/**
 * Work out sizes in several steps, one of which doesn't fit. Going round, each of them
 * would end with a small number, and there would be a block.
 *
 * @param const char *allocator_name
 *   Where the blocks come from.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_steps_that_go_round(const char *allocator_name) {
  // Two halves of SIZE_MAX and a bit more, twice: 16 without the check.
  size_t rows = allocator_size_multiply(SIZE_MAX / 2 + 5, 2);
  size_t cells = allocator_size_multiply(rows, 2);
  void *too_many_cells = allocator_allocate(cells, 1);
  size_t failure_count = report_on(allocator_name, "allocator_allocate()", too_many_cells == NULL, "a product with a step that doesn't fit");
  allocator_free(too_many_cells);

  // A header before them: 24 without the check.
  size_t with_header = allocator_size_add(rows, 16);
  void *too_large = allocator_allocate(1, with_header);
  failure_count += report_on(allocator_name, "allocator_allocate()", too_large == NULL, "a sum with a step that doesn't fit");
  allocator_free(too_large);
  return failure_count;
}

/**
 * Work out a size in steps that fit, and then a new size with one that doesn't.
 *
 * @param const char *allocator_name
 *   Where the blocks come from.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_right_steps(const char *allocator_name) {
  // 10 rows of 2 cells, and 16 bytes more.
  size_t rows = allocator_size_multiply(5, 2);
  size_t cells = allocator_size_multiply(rows, 2);
  size_t with_header = allocator_size_add(cells, 16);
  unsigned char *block = allocator_allocate(with_header, 1);
  if (block == NULL) {
    return report_on(allocator_name, "allocator_allocate()", false, "36 bytes in several steps");
  }
  memset(block, 7, 36);
  size_t failure_count = report_on(allocator_name, "allocator_allocate()", with_header == 36, "36 bytes in several steps");

  // 16 without the check.
  size_t too_many_rows = allocator_size_multiply(SIZE_MAX / 4 + 2, 8);
  const void *resized = allocator_resize(block, too_many_rows, 2);
  failure_count += report_on(allocator_name, "allocator_resize()", resized == NULL && block[35] == 7, "a step that doesn't fit leaves the block");
  allocator_free(block);
  return failure_count;
}

/** {@inheritdoc} */
size_t run_allocator_unit_tests(const char *allocator_name) {
  size_t failure_count = test_sizes(allocator_name);
  failure_count += test_allocate(allocator_name);
  failure_count += test_allocate_zeroed(allocator_name);
  failure_count += test_refused_sizes(allocator_name);
  failure_count += test_larger_block(allocator_name);
  failure_count += test_smaller_block(allocator_name);
  failure_count += test_steps_that_go_round(allocator_name);
  failure_count += test_right_steps(allocator_name);
  return failure_count;
}
