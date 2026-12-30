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
 * @file allocator_strict_marks.h
 * @brief What stands in and around the blocks of the strict allocator, for the library only.
 */

#ifndef ALLOCATOR_STRICT_MARKS_H
#define ALLOCATOR_STRICT_MARKS_H

#include "../include/allocator_strict.h"
#include "alignment.h"

/**
 * The bytes on each side of a block that nobody may change. It is a multiple of
 * the alignment, so a block is aligned as the source's own is.
 */
#define GUARD_SIZE (2 * ALLOCATOR_ALIGNMENT)

/**
 * Give how many bytes of the source a block takes, with its guards.
 *
 * @param size_t size
 *   The size of the block in bytes.
 *
 * @return size_t
 *   The number of bytes; SIZE_MAX when it doesn't fit.
 */
size_t allocator_internal_strict_whole_size(size_t size);

/**
 * Fill a new block, and the guards on both sides of it.
 *
 * @param unsigned char *whole_block
 *   The memory from the source, with the size that allocator_internal_strict_whole_size() gives.
 * @param size_t size
 *   The size of the block in bytes.
 *
 * @return unsigned char*
 *   The block, which begins behind the first guard.
 */
unsigned char* allocator_internal_strict_fill_new(unsigned char *whole_block, size_t size);

/**
 * Fill a block that was freed. Its guards stay.
 *
 * @param void *block
 *   The block.
 * @param size_t size
 *   Its size in bytes.
 */
void allocator_internal_strict_fill_freed(void *block, size_t size);

/**
 * Count a mistake, and tell the program about it. The caller doesn't have the
 * lock, so the program's function may take its time.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param enum allocator_mistake mistake
 *   What was found.
 * @param const struct allocator_block_record *record
 *   The block.
 */
void allocator_internal_strict_tell(struct allocator_strict *strict, enum allocator_mistake mistake, const struct allocator_block_record *record);

/**
 * Look at the guards of a block, and at its own bytes when it was freed.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param const struct allocator_block_record *record
 *   The block.
 */
void allocator_internal_strict_check_block(struct allocator_strict *strict, const struct allocator_block_record *record);

#endif // ALLOCATOR_STRICT_MARKS_H
