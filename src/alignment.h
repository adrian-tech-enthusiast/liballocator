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
 * @file alignment.h
 * @brief Where a block may start, for the library only.
 */

#ifndef ALIGNMENT_H
#define ALIGNMENT_H

#include <stddef.h>

/**
 * Every block starts at a multiple of this, so it can hold a value of any type.
 */
#define ALLOCATOR_ALIGNMENT _Alignof(max_align_t)

/**
 * Give how many bytes of an array come before the first place where a block may start.
 *
 * @param const void *memory
 *   The array.
 *
 * @return size_t
 *   The number of bytes, less than ALLOCATOR_ALIGNMENT.
 */
size_t allocator_internal_skipped_size(const void *memory);

#endif // ALIGNMENT_H
