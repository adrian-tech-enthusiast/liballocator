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
 * @file allocator_analyzer_functions.h
 * @brief The functions of allocator.h that ask for a block or free one, and those of the list, in
 *   words that gcc's static analyzer knows.
 *
 * With ALLOCATOR_FOR_ANALYZER, allocator.h and allocator_list.h include this header in place of
 * their own functions. No program includes it itself: allocator_analyzer.h says how to use it. The
 * functions for one type, for a text and for a table call these, so the analyzer sees through them.
 */

#ifndef ALLOCATOR_ANALYZER_FUNCTIONS_H
#define ALLOCATOR_ANALYZER_FUNCTIONS_H

#include <stddef.h>
#include <stdlib.h>
#include "allocator_list_type.h"

/**
 * Allocate a block, as allocator.h says.
 *
 * @param size_t count
 *   The number of items.
 * @param size_t size
 *   The size of one item.
 *
 * @return void*
 *   The block, or NULL.
 */
static inline void* allocator_allocate(size_t count, size_t size) {
  return malloc(count * size);
}

/**
 * Allocate a block with every byte 0, as allocator.h says.
 *
 * @param size_t count
 *   The number of items.
 * @param size_t size
 *   The size of one item.
 *
 * @return void*
 *   The block, or NULL.
 */
static inline void* allocator_allocate_zeroed(size_t count, size_t size) {
  return calloc(count, size);
}

/**
 * Give a block another size, as allocator.h says.
 *
 * @param void *block
 *   The block, or NULL.
 * @param size_t count
 *   The number of items.
 * @param size_t size
 *   The size of one item.
 *
 * @return void*
 *   The block with its new size, or NULL.
 */
static inline void* allocator_resize(void *block, size_t count, size_t size) {
  // After realloc() with NULL, the analyzer takes NULL for freed, and calls the next such request a
  // double free.
  if (block == NULL) {
    return malloc(count * size);
  }
  return realloc(block, count * size);
}

/**
 * Free a block, as allocator.h says.
 *
 * @param void *block
 *   The block, or NULL.
 */
static inline void allocator_free(void *block) {
  free(block);
}

/**
 * Start a list, as allocator_list.h says.
 *
 * @param struct allocator_list *list
 *   The list.
 * @param size_t item_size
 *   The bytes of one item.
 */
static inline void allocator_list_start(struct allocator_list *list, size_t item_size) {
  *list = (struct allocator_list){.items = NULL, .count = 0, .capacity = 0, .item_size = item_size};
}

/**
 * Add one item at the end of a list, as allocator_list.h says.
 *
 * @param struct allocator_list *list
 *   The list.
 *
 * @return void*
 *   The place of the item, or NULL.
 */
static inline void* allocator_list_add(struct allocator_list *list) {
  if (list->count == list->capacity) {
    size_t new_capacity = (list->capacity == 0) ? 16 : list->capacity * 2;
    void *new_items = allocator_resize(list->items, new_capacity, list->item_size);
    if (new_items == NULL) {
      return NULL;
    }
    list->items = new_items;
    list->capacity = new_capacity;
  }
  char *bytes = list->items;
  char *place = &bytes[list->count * list->item_size];
  list->count++;
  return place;
}

/**
 * Add several items at the end of a list, as allocator_list.h says.
 *
 * @param struct allocator_list *list
 *   The list.
 * @param size_t count
 *   How many items to add, at least 1.
 *
 * @return void*
 *   The place of the first new item, or NULL.
 */
static inline void* allocator_list_add_many(struct allocator_list *list, size_t count) {
  if (count > list->capacity - list->count) {
    void *new_items = allocator_resize(list->items, list->count + count, list->item_size);
    if (new_items == NULL) {
      return NULL;
    }
    list->items = new_items;
    list->capacity = list->count + count;
  }
  char *bytes = list->items;
  char *place = &bytes[list->count * list->item_size];
  list->count += count;
  return place;
}

/**
 * Take one item out of a list, as allocator_list.h says.
 *
 * It is the function of the library itself. In the analyzer's words it would copy the items behind
 * the one that goes. The analyzer doesn't follow a loop to its last item, so it takes some of them
 * for items that were never written, and warns about a right program. Without the words, it knows
 * only that the list and its items can be different afterwards.
 *
 * @param struct allocator_list *list
 *   The list.
 * @param size_t index
 *   The place of the item.
 */
void allocator_list_remove(struct allocator_list *list, size_t index);

/**
 * Take all items out of a list, as allocator_list.h says.
 *
 * @param struct allocator_list *list
 *   The list.
 */
static inline void allocator_list_clear(struct allocator_list *list) {
  list->count = 0;
}

/**
 * Free the memory of a list, as allocator_list.h says.
 *
 * @param struct allocator_list *list
 *   The list.
 */
static inline void allocator_list_free(struct allocator_list *list) {
  allocator_free(list->items);
  list->items = NULL;
  list->count = 0;
  list->capacity = 0;
}

#endif // ALLOCATOR_ANALYZER_FUNCTIONS_H
