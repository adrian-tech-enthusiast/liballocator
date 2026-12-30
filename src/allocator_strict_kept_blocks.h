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
 * @file allocator_strict_kept_blocks.h
 * @brief The freed blocks that the strict allocator keeps back, for the library only.
 */

#ifndef ALLOCATOR_STRICT_KEPT_BLOCKS_H
#define ALLOCATOR_STRICT_KEPT_BLOCKS_H

#include "../include/allocator_strict.h"

/**
 * Put a freed block behind the others that are kept back.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param const struct allocator_block_record *record
 *   The block.
 */
void allocator_internal_strict_keep_back(struct allocator_strict *strict, const struct allocator_block_record *record);

/**
 * Give blocks that are kept back to the source, the oldest one first.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param size_t most_bytes
 *   How many bytes of them may stay.
 */
void allocator_internal_strict_give_back_above(struct allocator_strict *strict, size_t most_bytes);

#endif // ALLOCATOR_STRICT_KEPT_BLOCKS_H
