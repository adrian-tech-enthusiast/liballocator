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
 * @file number_list.h
 * @brief A list of numbers for the library only, in memory from a source that the caller
 *   names.
 */

#ifndef NUMBER_LIST_H
#define NUMBER_LIST_H

#include <stddef.h>
#include "../include/allocator_status_codes.h"
#include "../include/allocator_type.h"

/**
 * A list of numbers that grows.
 */
struct allocator_number_list {

  /**
   * The numbers, or NULL while there is none.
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
   * How many there is room for.
   *
   * @var size_t capacity.
   */
  size_t capacity;
};

/**
 * Start a list without a number.
 *
 * @param struct allocator_number_list *list
 *   The list.
 */
void allocator_internal_number_list_start(struct allocator_number_list *list);

/**
 * Put a number at the end of a list.
 *
 * @param struct allocator_number_list *list
 *   The list.
 * @param size_t number
 *   The number.
 * @param const struct allocator *source
 *   Where the memory of the list comes from.
 *
 * @return enum allocator_status
 *   ALLOCATOR_OK when it is there. Otherwise the list is as it was: ALLOCATOR_NO_MEMORY, or
 *   ALLOCATOR_TOO_LARGE for a list whose size doesn't fit into a size_t.
 */
enum allocator_status allocator_internal_number_list_add(struct allocator_number_list *list, size_t number, const struct allocator *source);

/**
 * Put a number into a list that goes from the smallest to the largest, unless it is
 * there already.
 *
 * @param struct allocator_number_list *list
 *   The list.
 * @param size_t number
 *   The number.
 * @param const struct allocator *source
 *   Where the memory of the list comes from.
 *
 * @return enum allocator_status
 *   ALLOCATOR_OK when it is there. Otherwise the list is as it was: ALLOCATOR_NO_MEMORY, or
 *   ALLOCATOR_TOO_LARGE for a list whose size doesn't fit into a size_t.
 */
enum allocator_status allocator_internal_number_list_insert(struct allocator_number_list *list, size_t number, const struct allocator *source);

/**
 * Add up the numbers of a list.
 *
 * @param const struct allocator_number_list *list
 *   The list.
 *
 * @return size_t
 *   The sum; 0 for a list without a number.
 */
size_t allocator_internal_number_list_sum(const struct allocator_number_list *list);

/**
 * Give the memory of a list back. It is without a number then.
 *
 * @param struct allocator_number_list *list
 *   The list.
 * @param const struct allocator *source
 *   Where its memory came from.
 */
void allocator_internal_number_list_free(struct allocator_number_list *list, const struct allocator *source);

#endif // NUMBER_LIST_H
