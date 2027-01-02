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
 * @file allocator_arrays.h
 * @brief Make and free all arrays of an object from one list.
 *
 * An object with several arrays names each one twice, where it is made and where it is freed. When
 * a new array is forgotten in one of the two, a block is left, or a field without an address is
 * used. With one function that writes the list, each array stands in one place:
 *
 *   static void list_arrays(struct network *network, struct allocator_array *arrays_out) {
 *     size_t cells = allocator_size_multiply(network->rows, network->columns);
 *     arrays_out[0] = (struct allocator_array){.doubles = &network->weights, .count = cells};
 *     arrays_out[1] = (struct allocator_array){.doubles = &network->bias, .count = network->rows};
 *     arrays_out[2] = (struct allocator_array){.sizes = &network->order, .count = network->rows};
 *   }
 */

#ifndef ALLOCATOR_ARRAYS_H
#define ALLOCATOR_ARRAYS_H

#include <stddef.h>
#include "allocator_status_codes.h"

/**
 * One array of an object. One of the two addresses is there, and the other one is NULL.
 */
struct allocator_array {

  /**
   * The address of the object's field for an array of double, such as &network->weights.
   *
   * @var double **doubles.
   */
  double **doubles;

  /**
   * The address of the object's field for an array of size_t.
   *
   * @var size_t **sizes.
   */
  size_t **sizes;

  /**
   * The number of values. SIZE_MAX, what allocator_size.h gives for a size that doesn't fit, is
   * refused.
   *
   * @var size_t count.
   */
  size_t count;
};

/**
 * Make all arrays of a list, each with every value 0, and put their addresses into the fields of
 * the object. What the fields held before doesn't matter, and isn't freed.
 *
 * The sizes are looked at before the first block, so an impossible object costs no memory.
 *
 * @param const struct allocator_array *arrays
 *   The list.
 * @param size_t count
 *   The number of arrays. 0 is refused.
 *
 * @return enum allocator_status
 *   ALLOCATOR_OK when all arrays are there. Otherwise there is none, and every field of the list is
 *   NULL, so the object can be destroyed: ALLOCATOR_NO_MEMORY, ALLOCATOR_TOO_LARGE for a number of
 *   values that no array can have, or ALLOCATOR_BAD_ARGUMENT when an array has no values, when an
 *   entry has no field or both, or when a field stands in two entries.
 *   Without a list, nobody knows the fields, and they stay as they were: ALLOCATOR_BAD_ARGUMENT for
 *   one that is NULL or empty, and ALLOCATOR_TOO_LARGE for a number of arrays that no list can
 *   have, such as one that went below 0.
 */
enum allocator_status allocator_create_arrays(const struct allocator_array *arrays, size_t count);

/**
 * Free all arrays of a list, and set the fields of the object to NULL.
 *
 * @param const struct allocator_array *arrays
 *   The list, the same as for allocator_create_arrays(). A field that is NULL already stays so, and
 *   one that stands in two entries is freed once. Without a list, nothing happens.
 * @param size_t count
 *   The number of arrays. Nothing happens for one that no list can have.
 */
void allocator_free_arrays(const struct allocator_array *arrays, size_t count);

#endif // ALLOCATOR_ARRAYS_H
