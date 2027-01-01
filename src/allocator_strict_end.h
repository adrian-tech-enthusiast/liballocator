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
 * @file allocator_strict_end.h
 * @brief The end of a strict allocator without its count, for the library only.
 */

#ifndef ALLOCATOR_STRICT_END_H
#define ALLOCATOR_STRICT_END_H

#include "../include/allocator_strict.h"

/**
 * Look at every block, give back those that were freed, and tell each one that is left. The number
 * of mistakes stands in the strict allocator afterwards.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator, which is started.
 */
void allocator_internal_strict_end(struct allocator_strict *strict);

#endif // ALLOCATOR_STRICT_END_H
