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
 * @file capacity.h
 * @brief How an array grows, for the library only.
 */

#ifndef CAPACITY_H
#define CAPACITY_H

#include <stddef.h>

/**
 * Give the capacity that a full array gets next.
 *
 * @param size_t capacity
 *   How many items it has room for now, or 0.
 *
 * @return size_t
 *   Twice as many, or 16 for the first block; SIZE_MAX when that doesn't fit.
 */
size_t allocator_internal_next_capacity(size_t capacity);

#endif // CAPACITY_H
