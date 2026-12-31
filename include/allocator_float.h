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
 * @file allocator_float.h
 * @brief Allocate arrays of float. The other types of allocator.h are used more, so it doesn't
 *   include this header.
 */

#ifndef ALLOCATOR_FLOAT_H
#define ALLOCATOR_FLOAT_H

#include <stddef.h>
#include "allocator.h"

/**
 * Allocate an array of float, whose values nobody has set yet.
 *
 * @param size_t count
 *   The number of values, and not of bytes. 0 is refused.
 *
 * @return float*
 *   The array, which allocator_free() frees. NULL when allocator_allocate() would give it.
 */
static inline float* allocator_allocate_float(size_t count) {
  return allocator_allocate(count, sizeof(float));
}

/**
 * Allocate an array of float with every value 0.
 *
 * @param size_t count
 *   The number of values, and not of bytes. 0 is refused.
 *
 * @return float*
 *   The array, which allocator_free() frees. NULL when allocator_allocate() would give it.
 */
static inline float* allocator_allocate_zeroed_float(size_t count) {
  return allocator_allocate_zeroed(count, sizeof(float));
}

#endif // ALLOCATOR_FLOAT_H
