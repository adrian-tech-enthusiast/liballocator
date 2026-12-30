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
 * @file kind_allocator.h
 * @brief An allocator that hides every mistake.
 */

#ifndef KIND_ALLOCATOR_H
#define KIND_ALLOCATOR_H

#include "../include/allocator_type.h"

/**
 * Start the kindest allocator that the C standard allows, with all blocks gone.
 * It hides every mistake: a new block is full of zeros, one that grows stays where
 * it is, a freed one keeps its bytes, and there is unused room on both sides.
 *
 * Its blocks come from one array, so AddressSanitizer and Valgrind say nothing.
 *
 * @return struct allocator
 *   The allocator. It gives 32 blocks of up to 4,000 bytes.
 */
struct allocator start_kind_allocator(void);

#endif // KIND_ALLOCATOR_H
