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
 * @file number_list.c
 * @brief A list of numbers that doubles its memory when it is full. A stress run writes into it
 *   what its first rounds show.
 */

#include <stdint.h>
#include <string.h>
#include "../include/allocator_size.h"
#include "capacity.h"
#include "number_list.h"

/**
 * Get a larger array for the numbers of a list. The list itself stays as it is.
 *
 * @param const struct allocator_number_list *list
 *   The list.
 * @param size_t size
 *   The size of the array in bytes.
 * @param const struct allocator *source
 *   Where it comes from.
 *
 * @return size_t*
 *   The array, with the numbers of the list; NULL when there is no memory.
 */
static size_t* number_list_get_larger_array(const struct allocator_number_list *list, size_t size, const struct allocator *source) {
  if (list->numbers == NULL) {
    return source->allocate(size, source->context);
  }
  return source->resize(list->numbers, size, source->context);
}

/**
 * Make room for one more number.
 *
 * @param struct allocator_number_list *list
 *   The list.
 * @param const struct allocator *source
 *   Where its memory comes from.
 *
 * @return enum allocator_status
 *   ALLOCATOR_OK when there is room; ALLOCATOR_TOO_LARGE when its size doesn't fit into a
 *   size_t; ALLOCATOR_NO_MEMORY when the source gives none.
 */
static enum allocator_status number_list_make_room(struct allocator_number_list *list, const struct allocator *source) {
  if (list->count < list->capacity) {
    return ALLOCATOR_OK;
  }
  size_t capacity = allocator_internal_next_capacity(list->capacity);
  size_t size = allocator_size_multiply(capacity, sizeof(*list->numbers));
  if (size == SIZE_MAX) {
    return ALLOCATOR_TOO_LARGE;
  }
  size_t *numbers = number_list_get_larger_array(list, size, source);
  if (numbers == NULL) {
    return ALLOCATOR_NO_MEMORY;
  }
  list->numbers = numbers;
  list->capacity = capacity;
  return ALLOCATOR_OK;
}

/**
 * Find the place of a number in a list that goes from the smallest to the largest.
 *
 * @param const struct allocator_number_list *list
 *   The list.
 * @param size_t number
 *   The number.
 *
 * @return size_t
 *   The index of the first number that isn't smaller; the count of the list when all
 *   are.
 */
static size_t number_list_find_place(const struct allocator_number_list *list, size_t number) {
  // The place is somewhere from start to end, and each step halves that part.
  size_t start = 0;
  size_t end = list->count;
  while (start < end) {
    size_t middle = start + (end - start) / 2;
    if (list->numbers[middle] < number) {
      start = middle + 1;
    } else {
      end = middle;
    }
  }
  return start;
}

/** {@inheritdoc} */
void allocator_internal_number_list_start(struct allocator_number_list *list) {
  list->numbers = NULL;
  list->count = 0;
  list->capacity = 0;
}

/** {@inheritdoc} */
enum allocator_status allocator_internal_number_list_add(struct allocator_number_list *list, size_t number, const struct allocator *source) {
  enum allocator_status status = number_list_make_room(list, source);
  if (status != ALLOCATOR_OK) {
    return status;
  }
  list->numbers[list->count] = number;
  list->count++;
  return ALLOCATOR_OK;
}

/** {@inheritdoc} */
enum allocator_status allocator_internal_number_list_insert(struct allocator_number_list *list, size_t number, const struct allocator *source) {
  size_t place = number_list_find_place(list, number);
  if (place < list->count && list->numbers[place] == number) {
    return ALLOCATOR_OK;
  }
  enum allocator_status status = number_list_make_room(list, source);
  if (status != ALLOCATOR_OK) {
    return status;
  }
  size_t moved_count = list->count - place;
  memmove(&list->numbers[place + 1], &list->numbers[place], moved_count * sizeof(*list->numbers));
  list->numbers[place] = number;
  list->count++;
  return ALLOCATOR_OK;
}

/** {@inheritdoc} */
size_t allocator_internal_number_list_sum(const struct allocator_number_list *list) {
  size_t sum = 0;
  for (size_t i = 0; i < list->count; i++) {
    sum += list->numbers[i];
  }
  return sum;
}

/** {@inheritdoc} */
void allocator_internal_number_list_free(struct allocator_number_list *list, const struct allocator *source) {
  if (list->numbers != NULL) {
    source->release(list->numbers, source->context);
  }
  allocator_internal_number_list_start(list);
}
