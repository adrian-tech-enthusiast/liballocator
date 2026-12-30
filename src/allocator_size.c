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
 * @file allocator_size.c
 * @brief Sums and products of sizes that become SIZE_MAX when they don't fit.
 */

#include <stdint.h>
#include "../include/allocator_size.h"

/** {@inheritdoc} */
size_t allocator_size_multiply(size_t first, size_t second) {
  if (second != 0 && first > SIZE_MAX / second) {
    return SIZE_MAX;
  }
  return first * second;
}

/** {@inheritdoc} */
size_t allocator_size_add(size_t first, size_t second) {
  if (first > SIZE_MAX - second) {
    return SIZE_MAX;
  }
  return first + second;
}
