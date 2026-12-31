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
 * @file list_unit_tests.c
 * @brief A list that grows item by item: its steps, its values, and what is refused.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <test.h>
#include "../include/allocator.h"
#include "../include/allocator_counter.h"
#include "../include/allocator_counter_failures.h"
#include "chosen_allocator.h"
#include "list_unit_tests.h"

/**
 * How many items the list gets, and what its capacity is then: 16, doubled six times.
 */
#define ITEM_COUNT 1000
#define LAST_CAPACITY 1024
#define REQUEST_COUNT 7

/**
 * An item that is no power of 2 long, so that a wrong step from one to the next is noticed.
 */
struct list_item {

  /**
   * Three times the index of the item.
   *
   * @var size_t number.
   */
  size_t number;

  /**
   * The index alone, as a check.
   *
   * @var size_t index.
   */
  size_t index;

  /**
   * One more than the index.
   *
   * @var size_t next_index.
   */
  size_t next_index;
};

/**
 * Add items to a list, up to the first one that finds no room.
 *
 * @param struct allocator_list *list
 *   The list.
 * @param size_t last_count
 *   How many items it has to have at the end.
 *
 * @return size_t
 *   How many calls gave another place than the last one of the list.
 */
static size_t add_items(struct allocator_list *list, size_t last_count) {
  size_t wrong_count = 0;
  while (list->count < last_count) {
    size_t index = list->count;
    struct list_item *place = allocator_list_add(list);
    if (place == NULL) {
      return wrong_count;
    }
    *place = (struct list_item){.number = 3 * index, .index = index, .next_index = index + 1};
    const struct list_item *items = list->items;
    wrong_count += (list->count == index + 1 && place == &items[index]) ? 0 : 1;
  }
  return wrong_count;
}

/**
 * Count the items of a list that don't hold what add_items() wrote.
 *
 * @param const struct allocator_list *list
 *   The list.
 *
 * @return size_t
 *   The number of wrong ones.
 */
static size_t count_wrong_items(const struct allocator_list *list) {
  const struct list_item *items = list->items;
  if (items == NULL) {
    return list->count;
  }
  size_t wrong_count = 0;
  for (size_t i = 0; i < list->count; i++) {
    bool is_right = items[i].number == 3 * i && items[i].index == i && items[i].next_index == i + 1;
    wrong_count += is_right ? 0 : 1;
  }
  return wrong_count;
}

/**
 * Let a list grow to its last item, and count the requests for memory.
 *
 * @param const struct allocator_counter *counter
 *   The counter, which is chosen.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_growth(const struct allocator_counter *counter) {
  struct allocator_list list;
  size_t calls_before = allocator_counter_calls(counter);
  allocator_list_start(&list, sizeof(struct list_item));
  bool is_empty = list.items == NULL && list.count == 0 && list.capacity == 0;
  bool is_quiet = (allocator_counter_calls(counter) == calls_before);
  size_t wrong_count = add_items(&list, ITEM_COUNT);
  size_t call_count = allocator_counter_calls(counter) - calls_before;
  wrong_count += count_wrong_items(&list);
  int failure_count = unit_test_report("a list that starts", is_empty && is_quiet, "it is empty, and asks for no memory");
  failure_count += unit_test_report("a list that grows", list.count == ITEM_COUNT && wrong_count == 0, "each item is where it was put");
  failure_count += unit_test_report("a list that grows", list.capacity == LAST_CAPACITY && call_count == REQUEST_COUNT, "it doubles from 16 to 1024, with one request each time");
  allocator_list_free(&list);
  return failure_count;
}

/**
 * Fill a list to its last place, without memory for a larger one, and add one more item then.
 *
 * @param struct allocator_counter *counter
 *   The counter, which is chosen.
 * @param struct allocator_list *list
 *   The list, which is full or empty.
 *
 * @return size_t
 *   0 when the list stayed as it was, and could grow later; otherwise more.
 */
static size_t refuse_growth_once(struct allocator_counter *counter, struct allocator_list *list) {
  struct allocator_list old_list = *list;
  allocator_counter_fail_once(counter, 1);
  size_t wrong_count = add_items(list, ITEM_COUNT);
  wrong_count += count_wrong_items(list);
  bool is_same = list->items == old_list.items && list->capacity == old_list.capacity && list->count == old_list.count;
  wrong_count += is_same ? 0 : 1;

  // One more item finds room now, and then all that the larger list has room for.
  wrong_count += add_items(list, list->count + 1);
  wrong_count += (list->count == old_list.count + 1) ? 0 : 1;
  size_t next_count = (list->capacity < ITEM_COUNT) ? list->capacity : ITEM_COUNT;
  return wrong_count + add_items(list, next_count);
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
  struct allocator_list list;
  allocator_list_start(&list, sizeof(struct list_item));
  size_t wrong_count = 0;
  for (size_t i = 0; i < REQUEST_COUNT; i++) {
    wrong_count += refuse_growth_once(counter, &list);
  }
  wrong_count += count_wrong_items(&list);
  int failure_count = unit_test_report("a list that grows", wrong_count == 0 && list.count == ITEM_COUNT, "without memory, it stays as it was, and can grow later");
  allocator_list_free(&list);
  return failure_count;
}

/**
 * Empty a list and fill it again, and free it and fill it again.
 *
 * @param const struct allocator_counter *counter
 *   The counter, which is chosen.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_second_use(const struct allocator_counter *counter) {
  struct allocator_list list;
  allocator_list_start(&list, sizeof(struct list_item));
  size_t wrong_count = add_items(&list, 20);
  const void *old_items = list.items;
  size_t calls_before = allocator_counter_calls(counter);
  allocator_list_clear(&list);
  bool is_cleared = list.count == 0 && list.items == old_items && list.capacity == 32;
  wrong_count += add_items(&list, 32);
  wrong_count += count_wrong_items(&list);
  bool is_kept = list.count == 32 && allocator_counter_calls(counter) == calls_before;
  int failure_count = unit_test_report("allocator_list_clear()", is_cleared, "no item is left, and the memory stays");
  failure_count += unit_test_report("allocator_list_clear()", is_kept && wrong_count == 0, "the next items need no new memory");

  size_t blocks_before = allocator_counter_blocks(counter);
  allocator_list_free(&list);
  bool is_freed = list.items == NULL && list.count == 0 && list.capacity == 0;
  is_freed = is_freed && allocator_counter_blocks(counter) == blocks_before - 1;
  wrong_count = add_items(&list, 3);
  wrong_count += count_wrong_items(&list);
  failure_count += unit_test_report("allocator_list_free()", is_freed, "the memory is freed, and the list is empty");
  failure_count += unit_test_report("allocator_list_free()", list.count == 3 && wrong_count == 0, "it can take new items of the same size");
  allocator_list_free(&list);
  return failure_count;
}

/**
 * A list that can't take one more item.
 */
struct refused_list {

  /**
   * What is wrong with it.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The number of its items, which is its capacity too.
   *
   * @var size_t count.
   */
  size_t count;

  /**
   * The size of an item.
   *
   * @var size_t item_size.
   */
  size_t item_size;
};

/**
 * The lists that are refused.
 */
static const struct refused_list refused_lists[] = {
  {"items of 0 bytes", 0, 0},
  {"twice the capacity would go round to 16", SIZE_MAX / 2 + 9, 1},
  {"twice the capacity fits, and its bytes don't", SIZE_MAX / 4, 4},
};

/**
 * Add an item to each list that is refused, and call each function without a list.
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
  for (size_t i = 0; i < sizeof(refused_lists) / sizeof(refused_lists[0]); i++) {
    const struct refused_list *test = &refused_lists[i];
    void *items = (test->count > 0) ? &number : NULL;
    struct allocator_list list = {.items = items, .count = test->count, .capacity = test->count, .item_size = test->item_size};
    const void *place = allocator_list_add(&list);
    bool is_same = list.items == items && list.count == test->count && list.capacity == test->count;
    failure_count += unit_test_report("allocator_list_add() refuses, and the list stays", place == NULL && is_same, test->name);
  }
  const void *place = allocator_list_add(NULL);
  allocator_list_start(NULL, 4);
  allocator_list_clear(NULL);
  allocator_list_free(NULL);
  size_t call_count = allocator_counter_calls(counter) - calls_before;
  failure_count += unit_test_report("allocator_list_add() refuses", place == NULL, "no list");
  failure_count += unit_test_report("allocator_list_add() refuses", call_count == 0, "nobody is asked for memory");
  return failure_count;
}

/** {@inheritdoc} */
int run_list_unit_tests(void) {
  struct allocator_counter counter;
  struct allocator functions;
  bool is_started = start_plain_counter(&counter, &functions);
  choose_allocator(&functions);
  int failure_count = unit_test_report("the counter behind a list", is_started, "it starts");
  failure_count += test_growth(&counter);
  failure_count += test_no_memory(&counter);
  failure_count += test_second_use(&counter);
  failure_count += test_refusals(&counter);
  size_t block_count = allocator_counter_blocks(&counter);
  failure_count += unit_test_report("a list that grows", block_count == 0, "nothing is left");
  choose_allocator(NULL);
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
