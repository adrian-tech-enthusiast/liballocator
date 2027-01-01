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
 * @file allocator_list.c
 * @brief A list that grows with each item.
 */

#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <num_size.h>
#include "../include/allocator.h"
#include "../include/allocator_size.h"
#include "capacity.h"

/** {@inheritdoc} */
void allocator_list_start(struct allocator_list *list, size_t item_size) {
  if (list == NULL) {
    return;
  }
  *list = (struct allocator_list){.items = NULL, .count = 0, .capacity = 0, .item_size = item_size};
}

/**
 * Make room for more items in a list.
 *
 * @param struct allocator_list *list
 *   The list.
 * @param size_t count
 *   How many more items it gets.
 *
 * @return bool
 *   True when there is room. False without memory, and the list is as it was.
 */
static bool list_make_room(struct allocator_list *list, size_t count) {
  size_t needed_capacity = allocator_size_add(list->count, count);
  if (needed_capacity <= list->capacity) {
    return true;
  }
  size_t next_capacity = allocator_internal_next_capacity(list->capacity);
  size_t new_capacity = num_larger_size(next_capacity, needed_capacity);
  void *new_items = allocator_resize(list->items, new_capacity, list->item_size);
  if (new_items == NULL) {
    return false;
  }
  list->items = new_items;
  list->capacity = new_capacity;
  return true;
}

/** {@inheritdoc} */
void* allocator_list_add(struct allocator_list *list) {
  return allocator_list_add_many(list, 1);
}

/** {@inheritdoc} */
void* allocator_list_add_many(struct allocator_list *list, size_t count) {
  if (list == NULL || count == 0) {
    return NULL;
  }
  bool has_room = list_make_room(list, count);
  if (!has_room) {
    return NULL;
  }
  unsigned char *bytes = list->items;
  void *place = bytes + list->count * list->item_size;
  list->count += count;
  return place;
}

/** {@inheritdoc} */
void allocator_list_remove(struct allocator_list *list, size_t index) {
  if (list == NULL || index >= list->count) {
    return;
  }
  list->count--;
  unsigned char *bytes = list->items;
  unsigned char *place = bytes + index * list->item_size;
  size_t later_count = list->count - index;
  memmove(place, place + list->item_size, later_count * list->item_size);
}

/** {@inheritdoc} */
void allocator_list_clear(struct allocator_list *list) {
  if (list == NULL) {
    return;
  }
  list->count = 0;
}

/** {@inheritdoc} */
void allocator_list_free(struct allocator_list *list) {
  if (list == NULL) {
    return;
  }
  allocator_free(list->items);
  allocator_list_start(list, list->item_size);
}
