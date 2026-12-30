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
 * @file allocator.h
 * @brief Allocate, resize and free the memory of a program in one place, which
 *   the program can replace, and tell whether blocks overlap.
 *
 * - **Nothing is added to a block,** before it or after it, and only
 *   allocator_allocate_zeroed() sets its bytes. So with malloc() behind the
 *   functions, AddressSanitizer and Valgrind see exactly the block that the program
 *   asked for.
 * - **Several threads** can call each function but allocator_set() at once, when the
 *   functions of the allocator allow it, as those of malloc() do.
 * - **NULL is the only sign of a failure.** errno can hold anything then.
 */

#ifndef ALLOCATOR_H
#define ALLOCATOR_H

#include <stddef.h>
#include "allocator_type.h"

#ifdef __STDC_NO_ATOMICS__
#error "liballocator needs a compiler that has the atomics of C11, <stdatomic.h>."
#endif

/**
 * Set the program's own allocator, once, in place of malloc(), realloc() and
 * free().
 *
 * Call it at the start of the program, before the first block and the first
 * thread. The first request for a block closes the choice, because that block
 * would later go back to the wrong allocator. It closes it also when there is no
 * block to give, as in a build without malloc(). Only a request with a wrong
 * size, which is refused, leaves it open.
 *
 * @param const struct allocator *allocator
 *   The allocator. It is copied; what its context points to has to stay as long
 *   as the program uses memory.
 *
 * @return int
 *   0 when it is set. 1 when it is NULL or lacks a function, or when the choice
 *   is closed: nothing changes then.
 */
int allocator_set(const struct allocator *allocator);

#ifndef ALLOCATOR_FOR_ANALYZER // For gcc's analyzer, they stand in allocator_analyzer.h.

/**
 * Allocate a block for a number of items. When this number, or the size of one
 * item, has several parts itself, allocator_size.h works it out.
 *
 * @param size_t count
 *   The number of items. 0 is refused.
 * @param size_t size
 *   The size of one item. 0 is refused.
 *
 * @return void*
 *   The block, which allocator_free() frees. It is aligned like one of malloc():
 *   for every type that fits into it, except one that asks for more with
 *   _Alignas(). NULL when a number is 0, the items together take SIZE_MAX bytes
 *   or more, or there is no memory left. In a build without malloc(), also when
 *   no allocator is set.
 */
void* allocator_allocate(size_t count, size_t size);

/**
 * Allocate a block with every byte 0, in place of calloc().
 *
 * Take it when 0 is the value that the program wants, as for a table of sums. A
 * block that gets its values right away takes allocator_allocate(): the strict
 * allocator can only show a value that was never set when no 0 hides it.
 *
 * With every byte 0, a whole number is 0, and so is a float or a double of IEEE
 * 754, which nearly every system has. C doesn't promise that a pointer is NULL.
 *
 * @param size_t count
 *   The number of items. 0 is refused.
 * @param size_t size
 *   The size of one item. 0 is refused.
 *
 * @return void*
 *   The block, which allocator_free() frees. NULL when allocator_allocate() would
 *   give it.
 */
void* allocator_allocate_zeroed(size_t count, size_t size);

/**
 * Give a block another size. It may move, and then the old address is no longer
 * valid. The bytes that fit into both sizes stay the same.
 *
 * @param void *block
 *   The block, or NULL to allocate a new one.
 * @param size_t count
 *   The number of items. 0 is refused.
 * @param size_t size
 *   The size of one item. 0 is refused.
 *
 * @return void*
 *   The block with its new size. NULL when allocator_allocate() would give it:
 *   the old block is then as it was, and still has to be freed.
 */
void* allocator_resize(void *block, size_t count, size_t size);

/**
 * Make room for one more item in an array that grows. When the array is full, its
 * capacity doubles, so many items cost few new blocks. The first block has room for 16.
 *
 * @param void *block
 *   The array, which allocator_free() frees at the end. NULL while there is none.
 * @param size_t count
 *   The number of items in it.
 * @param size_t *capacity
 *   How many items it has room for: 0 while there is no array. It changes only when the
 *   array gets larger. NULL is refused.
 * @param size_t size
 *   The size of one item. 0 is refused.
 *
 * @return void*
 *   The array with room for one more item, at its old or at a new address. NULL when
 *   there is no memory, when there are more items than room, or when only one of the
 *   array and its capacity is there: both are then as they were, and the array still has
 *   to be freed. So keep its old address until the call has given a new one.
 */
void* allocator_make_room(void *block, size_t count, size_t *capacity, size_t size);

/**
 * Free a block. errno stays as it was, also when the allocator behind it changes it. So
 * a program can free its memory first, and then say why a file couldn't be opened.
 *
 * @param void *block
 *   A block of this library, or NULL to do nothing.
 */
void allocator_free(void *block);

#endif // ALLOCATOR_FOR_ANALYZER

/**
 * Tell whether two blocks share a byte. Then a write into one of them changes the other,
 * also when they start at different addresses. A function that writes its result into an
 * array of the caller asks this before it starts.
 *
 * The blocks may come from anywhere: they are arrays, or parts of one array. C compares
 * two addresses with < only inside one array, so this function compares the numbers that
 * stand for them, as uintptr_t. That needs a machine whose addresses are plain numbers,
 * one for each byte.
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
 * @return int
 *   1 when they do; otherwise 0, also when one starts right behind the other.
 */
int allocator_blocks_overlap(const void *first, size_t first_size, const void *second, size_t second_size);

/**
 * A block that a function reads or writes. allocator_blocks_are_apart() takes a list of
 * them.
 */
struct allocator_block {

  /**
   * Its first byte. NULL is a block that the caller left out. It shares nothing, whatever
   * its size is.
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
   * 1 when the function writes the block, also when it reads it too; 0 when it only reads
   * it. Any other number counts as 1.
   *
   * @var int is_written.
   */
  int is_written;
};

/**
 * Tell whether no block that a function writes shares a byte with another one of its
 * blocks. A function with several arrays of its caller asks this once, before it starts.
 *
 * Two blocks that are only read may share their bytes. Each other pair is compared, so the
 * order of the list doesn't matter. The time grows with the square of the number of
 * blocks: the list is meant for the arrays of one call, and not for thousands of blocks.
 *
 * @param const struct allocator_block *blocks
 *   The blocks, which may come from anywhere, as in allocator_blocks_overlap().
 * @param size_t count
 *   The number of blocks. An empty list is apart, also when it is NULL.
 *
 * @return int
 *   1 when none does; otherwise 0. It is 0 too when the list is NULL and the number isn't
 *   0, because nobody knows then.
 */
int allocator_blocks_are_apart(const struct allocator_block *blocks, size_t count);

#endif // ALLOCATOR_H
