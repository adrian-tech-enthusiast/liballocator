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
 * @file default_allocator.h
 * @brief The allocator of a program that sets none, for the library only.
 */

#ifndef DEFAULT_ALLOCATOR_H
#define DEFAULT_ALLOCATOR_H

#include "../include/allocator.h"

/**
 * Give the allocator of a program that sets none.
 *
 * @return const struct allocator*
 *   malloc(), realloc() and free(). In a build with ALLOCATOR_WITHOUT_MALLOC,
 *   one that never gives a block, and does nothing with an address that it gets.
 */
const struct allocator* allocator_internal_default(void);

/**
 * Give the source of an allocator for which the program names none.
 *
 * @return const struct allocator*
 *   The default; NULL in a build with ALLOCATOR_WITHOUT_MALLOC, whose default has no block
 *   to give.
 */
const struct allocator* allocator_internal_default_source(void);

#endif // DEFAULT_ALLOCATOR_H
