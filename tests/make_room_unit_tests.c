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
 * @file make_room_unit_tests.c
 * @brief An array that grows item by item: its steps, its values, and what is refused.
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <test.h>
#include "../include/allocator.h"
#include "../include/allocator_counter.h"
#include "../include/allocator_counter_failures.h"
#include "chosen_allocator.h"
#include "make_room_unit_tests.h"

/**
 * How many items the array gets, and what its capacity is then: 16, doubled six times.
 */
#define ITEM_COUNT 1000
#define LAST_CAPACITY 1024
#define REQUEST_COUNT 7

/**
 * An array that grows.
 */
struct grown_array {

  /**
   * Its numbers; NULL while there are none. Each one is three times its index.
   *
   * @var size_t *numbers.
   */
  size_t *numbers;

  /**
   * How many there are.
   *
   * @var size_t count.
   */
  size_t count;

  /**
   * How many it has room for.
   *
   * @var size_t capacity.
   */
  size_t capacity;
};

/**
 * Add numbers to an array, up to the first one that finds no room.
 *
 * @param struct grown_array *array
 *   The array.
 * @param size_t last_count
 *   How many numbers it has to have at the end.
 */
static void add_numbers(struct grown_array *array, size_t last_count) {
  while (array->count < last_count) {
    size_t *larger_array = allocator_make_room(array->numbers, array->count, &array->capacity, sizeof(*larger_array));
    if (larger_array == NULL) {
      return;
    }
    array->numbers = larger_array;
    array->numbers[array->count] = 3 * array->count;
    array->count++;
  }
}

/**
 * Count the numbers of an array that aren't three times their index.
 *
 * @param const struct grown_array *array
 *   The array.
 *
 * @return size_t
 *   The number of wrong ones.
 */
static size_t count_wrong_numbers(const struct grown_array *array) {
  size_t wrong_count = 0;
  for (size_t i = 0; i < array->count; i++) {
    wrong_count += (array->numbers[i] == 3 * i) ? 0 : 1;
  }
  return wrong_count;
}

/**
 * Let an array grow to its last item, and count the requests for memory.
 *
 * @param const struct allocator_counter *counter
 *   The counter, which is chosen.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_growth(const struct allocator_counter *counter) {
  struct grown_array array = {.numbers = NULL, .count = 0, .capacity = 0};
  size_t calls_before = allocator_counter_calls(counter);
  add_numbers(&array, ITEM_COUNT);
  size_t call_count = allocator_counter_calls(counter) - calls_before;
  size_t wrong_count = count_wrong_numbers(&array);
  allocator_free(array.numbers);
  int failure_count = unit_test_report("an array that grows", array.count == ITEM_COUNT && wrong_count == 0, "each number is where it was put");
  failure_count += unit_test_report("an array that grows", array.capacity == LAST_CAPACITY && call_count == REQUEST_COUNT, "it doubles from 16 to 1024, with one request each time");
  return failure_count;
}

/**
 * Fill an array to its last place, without memory for a larger one, and add one more item
 * then.
 *
 * @param struct allocator_counter *counter
 *   The counter, which is chosen.
 * @param struct grown_array *array
 *   The array, which is full or empty.
 *
 * @return size_t
 *   0 when the array stayed as it was, and could grow later; otherwise more.
 */
static size_t refuse_growth_once(struct allocator_counter *counter, struct grown_array *array) {
  size_t old_capacity = array->capacity;
  allocator_counter_fail_once(counter, 1);
  add_numbers(array, ITEM_COUNT);
  size_t wrong_count = count_wrong_numbers(array);
  wrong_count += (array->capacity == old_capacity && array->count == old_capacity) ? 0 : 1;

  // One more item finds room now, and then all that the larger array has room for.
  add_numbers(array, array->count + 1);
  wrong_count += (array->count == old_capacity + 1) ? 0 : 1;
  size_t next_count = (array->capacity < ITEM_COUNT) ? array->capacity : ITEM_COUNT;
  add_numbers(array, next_count);
  return wrong_count;
}

/**
 * Let each request for more memory fail once, and go on after it.
 *
 * @param struct allocator_counter *counter
 *   The counter, which is chosen.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_no_memory(struct allocator_counter *counter) {
  struct grown_array array = {.numbers = NULL, .count = 0, .capacity = 0};
  size_t wrong_count = 0;
  for (size_t i = 0; i < REQUEST_COUNT; i++) {
    wrong_count += refuse_growth_once(counter, &array);
  }
  wrong_count += count_wrong_numbers(&array);
  allocator_free(array.numbers);
  return unit_test_report("an array that grows", wrong_count == 0 && array.count == ITEM_COUNT, "without memory, it stays as it was, and can grow later");
}

/**
 * What allocator_make_room() has to refuse.
 */
struct refused_array {

  /**
   * What is wrong with it.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * True when there is an array; false for NULL.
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
   * The capacity.
   *
   * @var size_t capacity.
   */
  size_t capacity;

  /**
   * The size of an item.
   *
   * @var size_t size.
   */
  size_t size;
};

/**
 * The arrays that are refused.
 */
static const struct refused_array refused_arrays[] = {
  {"items of 0 bytes", true, 1, 2, 0},
  {"more items than room", true, 3, 2, 4},
  {"an array without its capacity", true, 0, 0, 4},
  {"a capacity without an array", false, 0, 2, 4},
  {"items without an array", false, 1, 0, 4},
  {"twice the capacity would go round to 16", true, SIZE_MAX / 2 + 9, SIZE_MAX / 2 + 9, 1},
  {"twice the capacity fits, and its bytes don't", true, SIZE_MAX / 4, SIZE_MAX / 4, 4},
};

/**
 * Hand in each array that is refused.
 *
 * @param const struct allocator_counter *counter
 *   The counter, which is chosen.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_refusals(const struct allocator_counter *counter) {
  int number = 0;
  int failure_count = 0;
  size_t calls_before = allocator_counter_calls(counter);
  for (size_t i = 0; i < sizeof(refused_arrays) / sizeof(refused_arrays[0]); i++) {
    const struct refused_array *test = &refused_arrays[i];
    size_t capacity = test->capacity;
    void *block = test->has_block ? &number : NULL;
    const void *answer = allocator_make_room(block, test->count, &capacity, test->size);
    failure_count += unit_test_report("allocator_make_room() refuses", answer == NULL && capacity == test->capacity, test->name);
  }
  const void *answer = allocator_make_room(&number, 0, NULL, 4);
  size_t call_count = allocator_counter_calls(counter) - calls_before;
  failure_count += unit_test_report("allocator_make_room() refuses", answer == NULL, "no place for the capacity");
  failure_count += unit_test_report("allocator_make_room() refuses", call_count == 0, "nobody is asked for memory");
  return failure_count;
}

/** {@inheritdoc} */
int run_make_room_unit_tests(void) {
  struct allocator_counter counter;
  struct allocator functions;
  bool is_started = start_plain_counter(&counter, &functions);
  choose_allocator(&functions);
  int failure_count = unit_test_report("the counter behind an array that grows", is_started, "it starts");
  failure_count += test_growth(&counter);
  failure_count += test_no_memory(&counter);
  failure_count += test_refusals(&counter);
  size_t block_count = allocator_counter_blocks(&counter);
  failure_count += unit_test_report("an array that grows", block_count == 0, "nothing is left");
  choose_allocator(NULL);
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
