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
 * @file capacity.c
 * @brief The steps in which an array grows.
 */

#include "../include/allocator_size.h"
#include "capacity.h"

/**
 * How many items the first block has room for.
 */
#define FIRST_CAPACITY 16

/** {@inheritdoc} */
size_t allocator_internal_next_capacity(size_t capacity) {
  if (capacity == 0) {
    return FIRST_CAPACITY;
  }
  return allocator_size_multiply(capacity, 2);
}
