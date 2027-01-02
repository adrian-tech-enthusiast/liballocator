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
 *
 * A program that uses only this header doesn't need to link the library.
 */

#ifndef ALLOCATOR_OVERLAP_H
#define ALLOCATOR_OVERLAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "allocator_size.h"

/**
 * A block that a function reads or writes. allocator_read_items() and allocator_written_items()
 * fill it for an array of any type, and allocator_read_doubles() and allocator_written_doubles()
 * for an array of double. A field that is left out by hand is false in silence, and then a block
 * that is written counts as one that is only read.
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
   * Its bytes. An empty block shares nothing. SIZE_MAX, a size that didn't fit, shares a byte with
   * every block that isn't empty.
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
 * Describe an array of any type that a function only reads:
 *
 *   allocator_read_items(order, count, sizeof(*order))
 *
 * @param const void *items
 *   The array, or NULL when the caller left it out.
 * @param size_t count
 *   The number of items, and not of bytes.
 * @param size_t item_size
 *   The bytes of one item.
 *
 * @return struct allocator_block
 *   The block, for the list of allocator_are_apart(). Its size is SIZE_MAX when the bytes don't
 *   fit into a size_t.
 */
static inline struct allocator_block allocator_read_items(const void *items, size_t count, size_t item_size) {
  size_t size = allocator_size_multiply(count, item_size);
  return (struct allocator_block){.start = items, .size = size, .is_written = false};
}

/**
 * Describe an array of any type that a function writes, also when it reads it too.
 *
 * @param const void *items
 *   The array, or NULL when the caller left it out.
 * @param size_t count
 *   The number of items, and not of bytes.
 * @param size_t item_size
 *   The bytes of one item.
 *
 * @return struct allocator_block
 *   The block, for the list of allocator_are_apart(). Its size is SIZE_MAX when the bytes don't
 *   fit into a size_t.
 */
static inline struct allocator_block allocator_written_items(const void *items, size_t count, size_t item_size) {
  size_t size = allocator_size_multiply(count, item_size);
  return (struct allocator_block){.start = items, .size = size, .is_written = true};
}

/**
 * Describe an array of double that a function only reads.
 *
 * @param const double *values
 *   The array, or NULL when the caller left it out.
 * @param size_t count
 *   The number of values, and not of bytes.
 *
 * @return struct allocator_block
 *   The block, for the list of allocator_are_apart().
 */
static inline struct allocator_block allocator_read_doubles(const double *values, size_t count) {
  return allocator_read_items(values, count, sizeof(double));
}

/**
 * Describe an array of double that a function writes, also when it reads it too.
 *
 * @param const double *values
 *   The array, or NULL when the caller left it out.
 * @param size_t count
 *   The number of values, and not of bytes.
 *
 * @return struct allocator_block
 *   The block, for the list of allocator_are_apart().
 */
static inline struct allocator_block allocator_written_doubles(const double *values, size_t count) {
  return allocator_written_items(values, count, sizeof(double));
}

/**
 * Tell whether two blocks share a byte. Then a write into one of them changes the other, also when
 * they start at different addresses. A function that writes its result into an array of the caller
 * asks this before it starts.
 *
 * @param const void *first
 *   The one block. NULL shares nothing, whatever its size is.
 * @param size_t first_size
 *   Its bytes. An empty block shares nothing, and SIZE_MAX, a size that didn't fit, shares a byte
 *   with every other one.
 * @param const void *second
 *   The other one.
 * @param size_t second_size
 *   Its bytes.
 *
 * @return bool
 *   True when they do; false also when one starts right behind the other.
 */
static inline bool allocator_are_overlapping(const void *first, size_t first_size, const void *second, size_t second_size) {
  if (first == NULL || second == NULL) {
    return false;
  }
  if (first_size == 0 || second_size == 0) {
    return false;
  }
  if (first_size == SIZE_MAX || second_size == SIZE_MAX) {
    return true;
  }

  // When they share a byte, the one that begins later begins inside the other. A difference below
  // 0 goes round to a very large number, which lies behind the end of each block.
  uintptr_t to_second = (uintptr_t)second - (uintptr_t)first;
  uintptr_t to_first = (uintptr_t)first - (uintptr_t)second;
  return to_second < first_size || to_first < second_size;
}

/**
 * Tell whether no block that a function writes shares a byte with another one of its blocks. A
 * function with several arrays of its caller asks this once, before it starts:
 *
 *   const struct allocator_block blocks[] = {
 *     allocator_read_doubles(input, rows * columns),
 *     allocator_read_doubles(weights, columns),
 *     allocator_written_doubles(output, rows),
 *     allocator_written_items(order, rows, sizeof(*order)),
 *   };
 *   if (!allocator_are_apart(blocks, sizeof(blocks) / sizeof(blocks[0]))) {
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
 *   True when none does. False too when nobody knows: when the list is NULL and the number isn't 0,
 *   and for a number that no list can have, such as one that went below 0.
 */
static inline bool allocator_are_apart(const struct allocator_block *blocks, size_t count) {
  if (blocks == NULL || !allocator_is_possible(count, sizeof(*blocks))) {
    return count == 0;
  }
  for (size_t i = 1; i < count; i++) {
    for (size_t j = 0; j < i; j++) {
      bool is_one_written = blocks[i].is_written || blocks[j].is_written;
      if (is_one_written && allocator_are_overlapping(blocks[i].start, blocks[i].size, blocks[j].start, blocks[j].size)) {
        return false;
      }
    }
  }
  return true;
}

#endif // ALLOCATOR_OVERLAP_H
