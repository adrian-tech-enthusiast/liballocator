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
 * @file allocator_size.h
 * @brief Work out the size of a block from several parts, without going round, and ask whether an
 * array of so many items can exist.
 *
 * A product or a sum that doesn't fit into a size_t goes round to a small number in C, and the
 * block is then too short. Here it becomes SIZE_MAX, and every later step gives SIZE_MAX too.
 * Each function that gives a block refuses this size, so one look at the end is enough. A program
 * that wants a message of its own compares the result with SIZE_MAX.
 *
 * - Only times 0 gives 0, also for SIZE_MAX: a table without a row needs no byte, however long a
 *   row would be.
 * - A result of exactly SIZE_MAX counts as too large, too: no block has so many bytes.
 * - Don't subtract from a result, or divide it, before that look: it would no longer be SIZE_MAX.
 * - A function that gets an array with its count asks allocator_is_possible() before it reads.
 *
 * A program that uses only this header doesn't need to link the library.
 *
 * @see https://docs.kernel.org/process/deprecated.html#open-coded-arithmetic-in-allocator-arguments
 *   The Linux kernel documentation, "open-coded arithmetic in allocator arguments": size_mul() and
 *   size_add() do the same.
 * @see https://man7.org/linux/man-pages/man3/malloc.3.html
 *   The Linux manual, malloc(3): no block has more than PTRDIFF_MAX bytes, because the distance of
 *   two places in it would overflow.
 */

#ifndef ALLOCATOR_SIZE_H
#define ALLOCATOR_SIZE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/**
 * Multiply two numbers, such as rows and columns.
 *
 * @param size_t first
 *   The first number.
 * @param size_t second
 *   The second number.
 *
 * @return size_t
 *   The product, or SIZE_MAX when it doesn't fit. It is 0 when one of the two is 0, whatever the
 *   other one is.
 */
static inline size_t allocator_size_multiply(size_t first, size_t second) {
  if (second != 0 && first > SIZE_MAX / second) {
    return SIZE_MAX;
  }
  return first * second;
}

/**
 * Add two numbers, such as the bytes of a header and of what follows it.
 *
 * @param size_t first
 *   The first number.
 * @param size_t second
 *   The second number.
 *
 * @return size_t
 *   The sum, or SIZE_MAX when it doesn't fit.
 */
static inline size_t allocator_size_add(size_t first, size_t second) {
  if (first > SIZE_MAX - second) {
    return SIZE_MAX;
  }
  return first + second;
}

/**
 * Tell whether an array of so many items can exist: one of at most PTRDIFF_MAX bytes.
 *
 * A count that went below 0, as in row_count - header_count, is a number near SIZE_MAX. A function
 * that gets an array and such a count reads behind the array until the system ends the program.
 * With this question before the first item, it can refuse the call:
 *
 *   if (values == NULL || !allocator_is_possible(count, sizeof(*values))) {
 *
 * It doesn't find a count that is only a little too large: nobody can see how long an array is.
 *
 * @param size_t count
 *   How many items the array has. 0 is possible. When the count is a product, take it from
 *   allocator_size_multiply(): SIZE_MAX is never possible.
 * @param size_t item_size
 *   The bytes of one item, such as sizeof(*values).
 *
 * @return bool
 *   True when it can. False for an item of 0 bytes, because no item is so small.
 */
static inline bool allocator_is_possible(size_t count, size_t item_size) {
  return item_size != 0 && count <= (size_t)PTRDIFF_MAX / item_size;
}

#endif // ALLOCATOR_SIZE_H
