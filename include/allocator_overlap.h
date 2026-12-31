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
 * @file allocator_overlap.h
 * @brief Tell whether blocks of memory share a byte, before a result is written over a value that
 *   is still needed.
 *
 * The blocks may come from anywhere: they are arrays, or parts of one array. C compares two
 * addresses with < only inside one array, so these functions compare the numbers that stand for
 * them, as uintptr_t. That needs a machine whose addresses are plain numbers, one for each byte.
 */

#ifndef ALLOCATOR_OVERLAP_H
#define ALLOCATOR_OVERLAP_H

#include <stdbool.h>
#include <stddef.h>

/**
 * A block that a function reads or writes.
 */
struct allocator_block {

  /**
   * Its first byte. NULL is a block that the caller left out. It shares nothing, whatever its size
   * is.
   *
   * @var const void *start.
   */
  const void *start;

  /**
   * Its bytes. An empty block shares nothing.
   *
   * @var size_t size.
   */
  size_t size;

  /**
   * True when the function writes the block, also when it reads it too; false when it only reads
   * it.
   *
   * @var bool is_written.
   */
  bool is_written;
};

/**
 * Tell whether two blocks share a byte. Then a write into one of them changes the other, also when
 * they start at different addresses. A function that writes its result into an array of the caller
 * asks this before it starts.
 *
 * @param const void *first
 *   The one block. NULL shares nothing, whatever its size is.
 * @param size_t first_size
 *   Its bytes. An empty block shares nothing.
 * @param const void *second
 *   The other one.
 * @param size_t second_size
 *   Its bytes.
 *
 * @return bool
 *   True when they do; false also when one starts right behind the other.
 */
bool allocator_are_overlapping(const void *first, size_t first_size, const void *second, size_t second_size);

/**
 * Tell whether no block that a function writes shares a byte with another one of its blocks. A
 * function with several arrays of its caller asks this once, before it starts.
 *
 * Two blocks that are only read may share their bytes. Each other pair is compared, so the order of
 * the list doesn't matter. The time grows with the square of the number of blocks: the list is
 * meant for the arrays of one call, and not for thousands of blocks.
 *
 * @param const struct allocator_block *blocks
 *   The blocks.
 * @param size_t count
 *   The number of blocks. An empty list is apart, also when it is NULL.
 *
 * @return bool
 *   True when none does. False too when the list is NULL and the number isn't 0, because nobody
 *   knows then.
 */
bool allocator_are_apart(const struct allocator_block *blocks, size_t count);

#endif // ALLOCATOR_OVERLAP_H
