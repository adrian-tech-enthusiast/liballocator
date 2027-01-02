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
 * @file allocator_arrays.c
 * @brief All arrays of an object, made and freed from one list.
 */

#include <stdbool.h>
#include "../include/allocator.h"

/**
 * Set every field of a list to NULL, without freeing anything.
 *
 * @param const struct allocator_array *arrays
 *   The list.
 * @param size_t count
 *   The number of arrays.
 */
static void clear_fields(const struct allocator_array *arrays, size_t count) {
  for (size_t i = 0; i < count; i++) {
    if (arrays[i].doubles != NULL) {
      *arrays[i].doubles = NULL;
    }
    if (arrays[i].sizes != NULL) {
      *arrays[i].sizes = NULL;
    }
  }
}

/**
 * Tell whether the field of an entry stands in an earlier entry too. The block of the first one
 * would be lost.
 *
 * @param const struct allocator_array *arrays
 *   The list.
 * @param size_t index
 *   Which entry it is. It has one field.
 *
 * @return bool
 *   True when it does.
 */
static bool is_listed_before(const struct allocator_array *arrays, size_t index) {
  for (size_t i = 0; i < index; i++) {
    if (arrays[i].doubles == arrays[index].doubles && arrays[i].sizes == arrays[index].sizes) {
      return true;
    }
  }
  return false;
}

/**
 * Look at one entry of a list.
 *
 * @param const struct allocator_array *arrays
 *   The list.
 * @param size_t index
 *   Which entry it is.
 *
 * @return enum allocator_status
 *   ALLOCATOR_OK when its array can be asked for.
 */
static enum allocator_status check_array(const struct allocator_array *arrays, size_t index) {
  const struct allocator_array *array = &arrays[index];
  bool has_doubles = (array->doubles != NULL);
  bool has_sizes = (array->sizes != NULL);
  if (has_doubles == has_sizes || array->count == 0 || is_listed_before(arrays, index)) {
    return ALLOCATOR_BAD_ARGUMENT;
  }
  size_t item_size = sizeof(double);
  if (has_sizes) {
    item_size = sizeof(size_t);
  }
  return allocator_is_possible(array->count, item_size) ? ALLOCATOR_OK : ALLOCATOR_TOO_LARGE;
}

/**
 * Look at every entry of a list.
 *
 * @param const struct allocator_array *arrays
 *   The list.
 * @param size_t count
 *   The number of arrays.
 *
 * @return enum allocator_status
 *   ALLOCATOR_OK when all arrays can be asked for. Otherwise what is wrong with the first one that
 *   can't.
 */
static enum allocator_status check_arrays(const struct allocator_array *arrays, size_t count) {
  for (size_t i = 0; i < count; i++) {
    enum allocator_status status = check_array(arrays, i);
    if (status != ALLOCATOR_OK) {
      return status;
    }
  }
  return ALLOCATOR_OK;
}

/**
 * Make one array.
 *
 * @param const struct allocator_array *array
 *   Its entry, which check_array() has found right.
 *
 * @return bool
 *   True when it is there; false without memory.
 */
static bool create_array(const struct allocator_array *array) {
  if (array->doubles != NULL) {
    *array->doubles = allocator_allocate_zeroed_double(array->count);
    return *array->doubles != NULL;
  }
  *array->sizes = allocator_allocate_zeroed_size_t(array->count);
  return *array->sizes != NULL;
}

/** {@inheritdoc} */
enum allocator_status allocator_create_arrays(const struct allocator_array *arrays, size_t count) {
  if (arrays == NULL || count == 0) {
    return ALLOCATOR_BAD_ARGUMENT;
  }
  if (!allocator_is_possible(count, sizeof(*arrays))) {
    return ALLOCATOR_TOO_LARGE;
  }
  clear_fields(arrays, count);
  enum allocator_status status = check_arrays(arrays, count);
  if (status != ALLOCATOR_OK) {
    return status;
  }
  for (size_t i = 0; i < count; i++) {
    if (!create_array(&arrays[i])) {
      allocator_free_arrays(arrays, count);
      return ALLOCATOR_NO_MEMORY;
    }
  }
  return ALLOCATOR_OK;
}

/** {@inheritdoc} */
void allocator_free_arrays(const struct allocator_array *arrays, size_t count) {
  if (arrays == NULL || !allocator_is_possible(count, sizeof(*arrays))) {
    return;
  }

  // Each field is NULL right after its block is gone, so a second entry with the same field finds
  // nothing to free.
  for (size_t i = 0; i < count; i++) {
    if (arrays[i].doubles != NULL) {
      allocator_free(*arrays[i].doubles);
      *arrays[i].doubles = NULL;
    }
    if (arrays[i].sizes != NULL) {
      allocator_free(*arrays[i].sizes);
      *arrays[i].sizes = NULL;
    }
  }
}
