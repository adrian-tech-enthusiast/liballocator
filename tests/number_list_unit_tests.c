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
 * @file number_list_unit_tests.c
 * @brief The tests of the list of numbers.
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <prng.h>
#include <test.h>
#include "../include/allocator_counter.h"
#include "../include/allocator_counter_failures.h"
#include "../src/number_list.h"
#include "chosen_allocator.h"
#include "number_list_unit_tests.h"

/**
 * How many numbers a list gets, and how many different ones there can be. The memory of
 * a list has room for 16 numbers, then for 32, for 64, and so on.
 */
#define NUMBER_COUNT 1000
#define LARGEST_NUMBER 300

/**
 * Put numbers at the end of a list.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_add(void) {
  struct allocator_number_list list;
  const struct allocator *plain = plain_allocator();
  allocator_internal_number_list_start(&list);
  size_t failed_count = 0;
  for (size_t i = 0; i < NUMBER_COUNT; i++) {
    enum allocator_status status = allocator_internal_number_list_add(&list, 3 * i, plain);
    failed_count += (status != ALLOCATOR_OK);
  }
  size_t wrong_count = 0;
  for (size_t i = 0; i < list.count; i++) {
    wrong_count += (list.numbers[i] != 3 * i);
  }
  int failure_count = unit_test_report("a list of numbers", failed_count == 0 && list.count == NUMBER_COUNT && wrong_count == 0, "each one stands behind the one before");
  allocator_internal_number_list_free(&list, plain);
  failure_count += unit_test_report("a list of numbers", list.numbers == NULL && list.count == 0 && list.capacity == 0, "it is empty after its memory went back");
  allocator_internal_number_list_free(&list, plain);
  return failure_count;
}

/**
 * Tell whether a list has each of some numbers once, from the smallest to the largest.
 *
 * @param const struct allocator_number_list *list
 *   The list.
 * @param const bool is_there[LARGEST_NUMBER + 1]
 *   For each number, true when the list has to have it.
 *
 * @return bool
 *   True when it has them, and nothing else.
 */
static bool is_list_of(const struct allocator_number_list *list, const bool is_there[LARGEST_NUMBER + 1]) {
  size_t place = 0;
  for (size_t number = 0; number <= LARGEST_NUMBER; number++) {
    if (is_there[number]) {
      if (place >= list->count || list->numbers[place] != number) {
        return false;
      }
      place++;
    }
  }
  return place == list->count;
}

/**
 * Put random numbers into a sorted list, most of them more than once.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_insert(void) {
  struct allocator_number_list list;
  const struct allocator *plain = plain_allocator();
  allocator_internal_number_list_start(&list);
  bool is_there[LARGEST_NUMBER + 1] = {false};
  size_t failed_count = 0;
  for (size_t i = 0; i < NUMBER_COUNT; i++) {
    size_t number = (size_t)(prng_child_seed(1, i) % (LARGEST_NUMBER + 1));
    is_there[number] = true;
    enum allocator_status status = allocator_internal_number_list_insert(&list, number, plain);
    failed_count += (status != ALLOCATOR_OK);
  }
  bool is_sorted = is_list_of(&list, is_there);
  bool is_right = failed_count == 0 && is_sorted;
  allocator_internal_number_list_free(&list, plain);
  return unit_test_report("a sorted list of numbers", is_right, "each number stands there once, from the smallest to the largest");
}

/**
 * Add up a list without a number, and one with a few.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_sum(void) {
  struct allocator_number_list list;
  const struct allocator *plain = plain_allocator();
  allocator_internal_number_list_start(&list);
  size_t empty_sum = allocator_internal_number_list_sum(&list);
  bool is_added = (allocator_internal_number_list_add(&list, 5, plain) == ALLOCATOR_OK);
  is_added = is_added && allocator_internal_number_list_add(&list, 0, plain) == ALLOCATOR_OK;
  is_added = is_added && allocator_internal_number_list_add(&list, 300, plain) == ALLOCATOR_OK;
  size_t sum = allocator_internal_number_list_sum(&list);
  allocator_internal_number_list_free(&list, plain);
  int failure_count = unit_test_report("the sum of a list", empty_sum == 0, "0 without a number");
  failure_count += unit_test_report("the sum of a list", is_added && sum == 305, "5, 0 and 300 are 305");
  return failure_count;
}

/**
 * Add the first number without memory for it.
 *
 * @return int
 *   0 when the test passed; otherwise 1.
 */
static int test_no_first_memory(void) {
  struct allocator_counter counter;
  struct allocator functions;
  struct allocator_number_list list;
  bool is_started = start_plain_counter(&counter, &functions);
  allocator_internal_number_list_start(&list);
  allocator_counter_fail_once(&counter, 1);
  enum allocator_status status = allocator_internal_number_list_add(&list, 5, &functions);
  bool is_empty = list.count == 0 && list.numbers == NULL;
  allocator_internal_number_list_free(&list, &functions);
  return unit_test_report("a list without memory", is_started && status == ALLOCATOR_NO_MEMORY && is_empty, "the first number is refused");
}

/**
 * Fill a list of even numbers to its last place, without memory for a larger one.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_full_list(void) {
  struct allocator_counter counter;
  struct allocator functions;
  struct allocator_number_list list;
  bool is_filled = start_plain_counter(&counter, &functions);
  allocator_internal_number_list_start(&list);
  for (size_t i = 0; i < 64; i++) {
    is_filled = is_filled && allocator_internal_number_list_insert(&list, 2 * i, &functions) == ALLOCATOR_OK;
  }
  allocator_counter_fail_once(&counter, 1);
  enum allocator_status insert_status = allocator_internal_number_list_insert(&list, 1, &functions);
  enum allocator_status same_status = allocator_internal_number_list_insert(&list, 126, &functions);
  bool is_same = list.count == 64 && list.numbers[1] == 2 && list.numbers[63] == 126;
  int failure_count = unit_test_report("a list without memory", is_filled, "there is room for 64 numbers");
  failure_count += unit_test_report("a list without memory", insert_status == ALLOCATOR_NO_MEMORY && is_same, "a number that needs more room is refused, and the list is as it was");
  failure_count += unit_test_report("a list without memory", same_status == ALLOCATOR_OK, "a number that is there already needs none");
  allocator_internal_number_list_free(&list, &functions);
  size_t block_count = allocator_counter_blocks(&counter);
  failure_count += unit_test_report("a list without memory", block_count == 0, "nothing is left");
  return failure_count;
}

/**
 * Add a number to a list that can't be: its next memory would have more bytes than there
 * are.
 *
 * @return int
 *   0 when the test passed; otherwise 1.
 */
static int test_largest_list(void) {
  struct allocator_counter counter;
  struct allocator functions;
  struct allocator_number_list list = {NULL, SIZE_MAX / 2, SIZE_MAX / 2};
  bool is_started = start_plain_counter(&counter, &functions);
  enum allocator_status status = allocator_internal_number_list_add(&list, 1, &functions);
  size_t call_count = allocator_counter_calls(&counter);
  return unit_test_report("the largest list", is_started && status == ALLOCATOR_TOO_LARGE && call_count == 0, "the source is never asked");
}

/** {@inheritdoc} */
int run_number_list_unit_tests(void) {
  int failure_count = test_add();
  failure_count += test_insert();
  failure_count += test_sum();
  failure_count += test_no_first_memory();
  failure_count += test_full_list();
  failure_count += test_largest_list();
  if (failure_count > 0) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
