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
#define FIRST_CAPACITY 16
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
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_growth(const struct allocator_counter *counter) {
  struct allocator_list list;
  size_t calls_before = allocator_counter_calls(counter);
  allocator_list_start(&list, sizeof(struct list_item));
  bool is_empty = list.items == NULL && list.count == 0 && list.capacity == 0;
  bool is_quiet = (allocator_counter_calls(counter) == calls_before);
  size_t wrong_count = add_items(&list, ITEM_COUNT);
  size_t call_count = allocator_counter_calls(counter) - calls_before;
  wrong_count += count_wrong_items(&list);
  size_t failure_count = unit_test_report("a list that starts", "it is empty, and asks for no memory", is_empty && is_quiet);
  failure_count += unit_test_report("a list that grows", "each item is where it was put", list.count == ITEM_COUNT && wrong_count == 0);
  failure_count += unit_test_report("a list that grows", "it doubles from 16 to 1024, with one request each time", list.capacity == LAST_CAPACITY && call_count == REQUEST_COUNT);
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
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_no_memory(struct allocator_counter *counter) {
  struct allocator_list list;
  allocator_list_start(&list, sizeof(struct list_item));
  size_t wrong_count = 0;
  for (size_t i = 0; i < REQUEST_COUNT; i++) {
    wrong_count += refuse_growth_once(counter, &list);
  }
  wrong_count += count_wrong_items(&list);
  size_t failure_count = unit_test_report("a list that grows", "without memory, it stays as it was, and can grow later", wrong_count == 0 && list.count == ITEM_COUNT);
  allocator_list_free(&list);
  return failure_count;
}

/**
 * Empty a list and fill it again, and free it and fill it again.
 *
 * @param const struct allocator_counter *counter
 *   The counter, which is chosen.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_second_use(const struct allocator_counter *counter) {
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
  size_t failure_count = unit_test_report("allocator_list_clear()", "no item is left, and the memory stays", is_cleared);
  failure_count += unit_test_report("allocator_list_clear()", "the next items need no new memory", is_kept && wrong_count == 0);

  size_t blocks_before = allocator_counter_blocks(counter);
  allocator_list_free(&list);
  bool is_freed = list.items == NULL && list.count == 0 && list.capacity == 0;
  is_freed = is_freed && allocator_counter_blocks(counter) == blocks_before - 1;
  wrong_count = add_items(&list, 3);
  wrong_count += count_wrong_items(&list);
  failure_count += unit_test_report("allocator_list_free()", "the memory is freed, and the list is empty", is_freed);
  failure_count += unit_test_report("allocator_list_free()", "it can take new items of the same size", list.count == 3 && wrong_count == 0);
  allocator_list_free(&list);
  return failure_count;
}

/**
 * Fill a list up to the last place of its first block, and take one item out.
 *
 * @param const struct allocator_counter *counter
 *   The counter, which is chosen.
 * @param size_t index
 *   The place of the item.
 *
 * @return bool
 *   True when the others stand one behind the other in their order, and one more item finds room
 *   behind them without new memory.
 */
static bool remove_item_at(const struct allocator_counter *counter, size_t index) {
  struct allocator_list list;
  allocator_list_start(&list, sizeof(struct list_item));
  size_t wrong_count = add_items(&list, FIRST_CAPACITY);
  const struct allocator_list old_list = list;
  size_t calls_before = allocator_counter_calls(counter);
  allocator_list_remove(&list, index);
  wrong_count += (list.items == old_list.items && list.capacity == old_list.capacity) ? 0 : 1;
  wrong_count += (list.count == FIRST_CAPACITY - 1) ? 0 : 1;
  const struct list_item *items = list.items;
  for (size_t i = 0; items != NULL && i < list.count; i++) {
    size_t old_index = (i < index) ? i : i + 1;
    bool is_right = items[i].number == 3 * old_index && items[i].index == old_index && items[i].next_index == old_index + 1;
    wrong_count += is_right ? 0 : 1;
  }
  wrong_count += add_items(&list, FIRST_CAPACITY);
  wrong_count += (list.count == FIRST_CAPACITY && allocator_counter_calls(counter) == calls_before) ? 0 : 1;
  allocator_list_free(&list);
  return wrong_count == 0;
}

/**
 * Take one item out of a list at each of its places, take the only item out, and ask for places
 * that aren't there.
 *
 * @param const struct allocator_counter *counter
 *   The counter, which is chosen.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_removal(const struct allocator_counter *counter) {
  size_t right_count = 0;
  for (size_t i = 0; i < FIRST_CAPACITY; i++) {
    right_count += remove_item_at(counter, i) ? 1 : 0;
  }
  size_t failure_count = unit_test_size("the places of a full list whose item can be taken out", right_count, FIRST_CAPACITY);

  struct allocator_list list;
  allocator_list_start(&list, sizeof(struct list_item));
  allocator_list_remove(NULL, 0);
  allocator_list_remove(&list, 0);
  bool is_empty = list.items == NULL && list.count == 0 && list.capacity == 0;
  failure_count += unit_test_report("allocator_list_remove()", "an empty list stays empty", is_empty);
  size_t wrong_count = add_items(&list, 3);
  allocator_list_remove(&list, 3);
  allocator_list_remove(&list, SIZE_MAX);
  wrong_count += count_wrong_items(&list);
  failure_count += unit_test_report("allocator_list_remove()", "a place behind the last item changes nothing", list.count == 3 && wrong_count == 0);
  for (size_t i = 0; i < 3; i++) {
    allocator_list_remove(&list, 0);
  }
  failure_count += unit_test_size("the items of a list after each one was taken out", list.count, 0);
  wrong_count = add_items(&list, 2);
  wrong_count += count_wrong_items(&list);
  failure_count += unit_test_report("allocator_list_remove()", "the list takes new items after its last one", list.count == 2 && wrong_count == 0);
  allocator_list_free(&list);
  return failure_count;
}

/**
 * Some items that are added with one call, and the room of the list then.
 */
struct added_items {

  /**
   * How many items.
   *
   * @var size_t count.
   */
  size_t count;

  /**
   * How many items the list has room for afterwards.
   *
   * @var size_t capacity.
   */
  size_t capacity;
};

/**
 * The steps in which the list with several items grows: it has 5, 16, 17, 117, 118 and 234 items.
 */
static const struct added_items added_items[] = {{5, 16}, {11, 16}, {1, 32}, {100, 117}, {1, 234}, {116, 234}};

/**
 * Add several items to a list with one call, and write what add_items() would write.
 *
 * @param struct allocator_list *list
 *   The list.
 * @param size_t count
 *   How many items.
 *
 * @return bool
 *   True when the place is the one behind the items that were there, and has room for the new ones.
 */
static bool add_many_items(struct allocator_list *list, size_t count) {
  size_t old_count = list->count;
  struct list_item *places = allocator_list_add_many(list, count);
  if (places == NULL || list->count != old_count + count) {
    return false;
  }
  for (size_t i = 0; i < count; i++) {
    size_t index = old_count + i;
    places[i] = (struct list_item){.number = 3 * index, .index = index, .next_index = index + 1};
  }
  const struct list_item *items = list->items;
  return places == &items[old_count];
}

/**
 * Let a list grow by several items at once, and count the requests for memory.
 *
 * @param const struct allocator_counter *counter
 *   The counter, which is chosen.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_many(const struct allocator_counter *counter) {
  struct allocator_list list;
  allocator_list_start(&list, sizeof(struct list_item));
  size_t calls_before = allocator_counter_calls(counter);
  size_t wrong_count = 0;
  size_t wrong_capacity_count = 0;
  for (size_t i = 0; i < sizeof(added_items) / sizeof(added_items[0]); i++) {
    bool is_right = add_many_items(&list, added_items[i].count);
    wrong_count += is_right ? 0 : 1;
    wrong_capacity_count += (list.capacity == added_items[i].capacity) ? 0 : 1;
  }
  wrong_count += count_wrong_items(&list);
  size_t call_count = allocator_counter_calls(counter) - calls_before;
  size_t failure_count = unit_test_report("allocator_list_add_many()", "each item is where it was put", list.count == 234 && wrong_count == 0);
  failure_count += unit_test_report("allocator_list_add_many()", "the room doubles, or is as large as the items need", wrong_capacity_count == 0 && call_count == 4);
  allocator_list_free(&list);
  return failure_count;
}

/**
 * Take the room for 100 items at the start, and add them one by one.
 *
 * @param const struct allocator_counter *counter
 *   The counter, which is chosen.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_room_at_the_start(const struct allocator_counter *counter) {
  struct allocator_list list;
  allocator_list_start(&list, sizeof(struct list_item));
  size_t calls_before = allocator_counter_calls(counter);
  bool is_added = add_many_items(&list, 100);
  allocator_list_clear(&list);
  size_t wrong_count = add_items(&list, 100);
  wrong_count += count_wrong_items(&list);
  size_t call_count = allocator_counter_calls(counter) - calls_before;
  bool is_right = is_added && list.count == 100 && wrong_count == 0;
  size_t failure_count = unit_test_report("allocator_list_add_many()", "the room for 100 items is taken with one request", is_right && call_count == 1);
  allocator_list_free(&list);
  return failure_count;
}

/**
 * Add more items than there is memory for, more than a size can count, and none.
 *
 * @param struct allocator_counter *counter
 *   The counter, which is chosen.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_refused_many(struct allocator_counter *counter) {
  struct allocator_list list;
  allocator_list_start(&list, sizeof(struct list_item));
  size_t wrong_count = add_items(&list, 3);
  const struct allocator_list old_list = list;
  allocator_counter_fail_once(counter, 1);
  const void *refused_place = allocator_list_add_many(&list, 14);
  const void *huge_place = allocator_list_add_many(&list, SIZE_MAX - 2); // With the 3 items, it goes round to 0.
  const void *no_place = allocator_list_add_many(&list, 0);
  const void *place_without_list = allocator_list_add_many(NULL, 1);
  bool is_same = list.items == old_list.items && list.capacity == old_list.capacity && list.count == old_list.count;
  wrong_count += count_wrong_items(&list);
  is_same = is_same && wrong_count == 0;
  size_t failure_count = unit_test_report("allocator_list_add_many() refuses", "without memory", refused_place == NULL);
  failure_count += unit_test_report("allocator_list_add_many() refuses", "a count that goes round with the items", huge_place == NULL);
  failure_count += unit_test_report("allocator_list_add_many() refuses", "no items", no_place == NULL);
  failure_count += unit_test_report("allocator_list_add_many() refuses", "no list", place_without_list == NULL);
  failure_count += unit_test_report("allocator_list_add_many() refuses", "and the list stays as it was", is_same);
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
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_refusals(const struct allocator_counter *counter) {
  int number = 0;
  size_t failure_count = 0;
  size_t calls_before = allocator_counter_calls(counter);
  for (size_t i = 0; i < sizeof(refused_lists) / sizeof(refused_lists[0]); i++) {
    const struct refused_list *test = &refused_lists[i];
    void *items = (test->count > 0) ? &number : NULL;
    struct allocator_list list = {.items = items, .count = test->count, .capacity = test->count, .item_size = test->item_size};
    const void *place = allocator_list_add(&list);
    bool is_same = list.items == items && list.count == test->count && list.capacity == test->count;
    failure_count += unit_test_report("allocator_list_add() refuses, and the list stays", test->name, place == NULL && is_same);
  }
  const void *place = allocator_list_add(NULL);
  allocator_list_start(NULL, 4);
  allocator_list_clear(NULL);
  allocator_list_free(NULL);
  size_t call_count = allocator_counter_calls(counter) - calls_before;
  failure_count += unit_test_report("allocator_list_add() refuses", "no list", place == NULL);
  failure_count += unit_test_report("allocator_list_add() refuses", "nobody is asked for memory", call_count == 0);
  return failure_count;
}

/** {@inheritdoc} */
size_t run_list_unit_tests(void) {
  struct allocator_counter counter;
  struct allocator functions;
  bool is_started = start_plain_counter(&counter, &functions);
  choose_allocator(&functions);
  size_t failure_count = unit_test_report("the counter behind a list", "it starts", is_started);
  failure_count += test_growth(&counter);
  failure_count += test_no_memory(&counter);
  failure_count += test_second_use(&counter);
  failure_count += test_removal(&counter);
  failure_count += test_many(&counter);
  failure_count += test_room_at_the_start(&counter);
  failure_count += test_refused_many(&counter);
  failure_count += test_refusals(&counter);
  size_t block_count = allocator_counter_blocks(&counter);
  failure_count += unit_test_report("a list that grows", "nothing is left", block_count == 0);
  choose_allocator(NULL);
  return failure_count;
}
