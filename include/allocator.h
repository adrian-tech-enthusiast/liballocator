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
 * @brief Allocate, resize and free the memory of a program in one place, which the program can
 *   replace.
 *
 * It includes the other headers that a program needs for its memory:
 * 1. allocator_status_codes.h has the answers of the calls that can fail.
 * 2. allocator_type.h has struct allocator, for a program that brings its own.
 * 3. allocator_size.h works out a size that has several parts.
 * 4. allocator_overlap.h tells whether arrays share a byte.
 *
 * allocator_float.h, allocator_arena.h and allocator_pool.h are for a program that asks for them.
 *
 * - Nothing is added to a block, before it or after it. Only the functions with "zeroed" in their
 *   name set its bytes, and allocator_allocate_text() the last one. So with malloc() behind the
 *   functions, AddressSanitizer and Valgrind see exactly the block that the program asked for.
 * - Several threads can call each function but allocator_set() at once, when the functions of the
 *   allocator allow it, as those of malloc() do.
 * - NULL is the only sign that there is no block: errno can hold anything then.
 */

#ifndef ALLOCATOR_H
#define ALLOCATOR_H

#include <stddef.h>
#include "allocator_overlap.h"
#include "allocator_size.h"
#include "allocator_status_codes.h"
#include "allocator_type.h"

#ifdef ALLOCATOR_FOR_ANALYZER // Only for gcc's analyzer: allocator_analyzer.h says how.
#include "allocator_analyzer_functions.h"
#endif

#ifdef __STDC_NO_ATOMICS__
#error "liballocator needs a compiler that has the atomics of C11, <stdatomic.h>."
#endif

/**
 * Set the program's own allocator, once, in place of malloc(), realloc() and free().
 *
 * Call it at the start of the program, before the first block and the first thread. The first
 * request for a block closes the choice, because that block would later go back to the wrong
 * allocator. It closes it also when there is no block to give, as in a build without malloc(). Only
 * a request with a wrong size, which is refused, leaves it open.
 *
 * @param const struct allocator *allocator
 *   The allocator. It is copied; what its context points to has to stay as long as the program uses
 *   memory.
 *
 * @return enum allocator_status
 *   ALLOCATOR_OK when it is set. Otherwise nothing changes: ALLOCATOR_BAD_ARGUMENT when it is NULL
 *   or lacks a function, and ALLOCATOR_TOO_LATE when the choice is closed.
 */
enum allocator_status allocator_set(const struct allocator *allocator);

#ifndef ALLOCATOR_FOR_ANALYZER // For gcc's analyzer, these five stand in allocator_analyzer_functions.h.

/**
 * Allocate a block for a number of items, such as structs. For double, size_t, int and char, the
 * functions below know the size of an item themselves.
 *
 * When the number of items has several parts, allocator_size.h works it out. A table of double or
 * size_t has a function of its own below.
 *
 * @param size_t count
 *   The number of items. 0 is refused.
 * @param size_t size
 *   The size of one item. 0 is refused.
 *
 * @return void*
 *   The block, which allocator_free() frees. It is aligned like one of malloc(): for every type
 *   that fits into it, except one that asks for more with _Alignas(). NULL when a number is 0, the
 *   items together take SIZE_MAX bytes or more, or there is no memory left. In a build without
 *   malloc(), also when no allocator is set.
 */
void* allocator_allocate(size_t count, size_t size);

/**
 * Allocate a block with every byte 0, in place of calloc().
 *
 * Take it when 0 is the value that the program wants, as for a table of sums. A block that gets its
 * values right away takes allocator_allocate(): the strict allocator can only show a value that was
 * never set when no 0 hides it.
 *
 * With every byte 0, a whole number is 0, and so is a float or a double of IEEE 754, which nearly
 * every system has. C doesn't promise that a pointer is NULL.
 *
 * @param size_t count
 *   The number of items. 0 is refused.
 * @param size_t size
 *   The size of one item. 0 is refused.
 *
 * @return void*
 *   The block, which allocator_free() frees. NULL when allocator_allocate() would give it.
 */
void* allocator_allocate_zeroed(size_t count, size_t size);

/**
 * Give a block another size. It may move, and then the old address is no longer valid. The bytes
 * that fit into both sizes stay the same.
 *
 * @param void *block
 *   The block, or NULL to allocate a new one.
 * @param size_t count
 *   The number of items. 0 is refused.
 * @param size_t size
 *   The size of one item. 0 is refused.
 *
 * @return void*
 *   The block with its new size. NULL when allocator_allocate() would give it: the old block is
 *   then as it was, and still has to be freed. So keep its address until the call has given a new
 *   one.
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
 * Free a block. errno stays as it was, also when the allocator behind it changes it. So a program
 * can free its memory first, and then say why a file couldn't be opened.
 *
 * @param void *block
 *   A block of this library, or NULL to do nothing.
 */
void allocator_free(void *block);

#endif // ALLOCATOR_FOR_ANALYZER

/**
 * Allocate an array of double, whose values nobody has set yet.
 *
 * @param size_t count
 *   The number of values, and not of bytes. 0 is refused.
 *
 * @return double*
 *   The array, which allocator_free() frees. NULL when allocator_allocate() would give it.
 */
static inline double* allocator_allocate_double(size_t count) {
  return allocator_allocate(count, sizeof(double));
}

/**
 * Allocate an array of double with every value 0.
 *
 * @param size_t count
 *   The number of values, and not of bytes. 0 is refused.
 *
 * @return double*
 *   The array, which allocator_free() frees. NULL when allocator_allocate() would give it.
 */
static inline double* allocator_allocate_zeroed_double(size_t count) {
  return allocator_allocate_zeroed(count, sizeof(double));
}

/**
 * Allocate an array of size_t, whose values nobody has set yet.
 *
 * @param size_t count
 *   The number of values, and not of bytes. 0 is refused.
 *
 * @return size_t*
 *   The array, which allocator_free() frees. NULL when allocator_allocate() would give it.
 */
static inline size_t* allocator_allocate_size_t(size_t count) {
  return allocator_allocate(count, sizeof(size_t));
}

/**
 * Allocate an array of size_t with every value 0.
 *
 * @param size_t count
 *   The number of values, and not of bytes. 0 is refused.
 *
 * @return size_t*
 *   The array, which allocator_free() frees. NULL when allocator_allocate() would give it.
 */
static inline size_t* allocator_allocate_zeroed_size_t(size_t count) {
  return allocator_allocate_zeroed(count, sizeof(size_t));
}

/**
 * Allocate an array of int, whose values nobody has set yet.
 *
 * @param size_t count
 *   The number of values, and not of bytes. 0 is refused.
 *
 * @return int*
 *   The array, which allocator_free() frees. NULL when allocator_allocate() would give it.
 */
static inline int* allocator_allocate_int(size_t count) {
  return allocator_allocate(count, sizeof(int));
}

/**
 * Allocate an array of int with every value 0.
 *
 * @param size_t count
 *   The number of values, and not of bytes. 0 is refused.
 *
 * @return int*
 *   The array, which allocator_free() frees. NULL when allocator_allocate() would give it.
 */
static inline int* allocator_allocate_zeroed_int(size_t count) {
  return allocator_allocate_zeroed(count, sizeof(int));
}

/**
 * Allocate an array of bytes, whose values nobody has set yet. For a text, take
 * allocator_allocate_text(), which has room for the zero byte at its end.
 *
 * @param size_t count
 *   The number of bytes. 0 is refused.
 *
 * @return char*
 *   The array, which allocator_free() frees. NULL when allocator_allocate() would give it.
 */
static inline char* allocator_allocate_char(size_t count) {
  return allocator_allocate(count, sizeof(char));
}

/**
 * Allocate an array of bytes with every value 0.
 *
 * @param size_t count
 *   The number of bytes. 0 is refused.
 *
 * @return char*
 *   The array, which allocator_free() frees. NULL when allocator_allocate() would give it.
 */
static inline char* allocator_allocate_zeroed_char(size_t count) {
  return allocator_allocate_zeroed(count, sizeof(char));
}

/**
 * Allocate a text: room for its characters, and for the zero byte behind them, which is set. Nobody
 * has set the characters yet.
 *
 * @param size_t length
 *   The number of characters, as strlen() gives it, without the zero byte. 0 gives an empty text.
 *
 * @return char*
 *   The text, which allocator_free() frees. NULL when allocator_allocate() would give it for the
 *   length and one byte more.
 */
static inline char* allocator_allocate_text(size_t length) {
  size_t size = allocator_size_add(length, 1);
  char *text = allocator_allocate(size, sizeof(char));
  if (text != NULL) {
    text[length] = '\0';
  }
  return text;
}

/**
 * Allocate a table of double, whose values nobody has set yet. The value in a row and a
 * column stands at table[row * columns + column].
 *
 * A table for each thread has three parts: allocator_size_multiply(thread_count, rows) is the
 * number of rows then, and a product that doesn't fit is refused here too.
 *
 * @param size_t rows
 *   The number of rows. 0 is refused.
 * @param size_t columns
 *   The number of columns. 0 is refused.
 *
 * @return double*
 *   The table, one block that allocator_free() frees. NULL when a number is 0, the table doesn't
 *   fit into a size_t, or there is no memory left.
 */
static inline double* allocator_allocate_double_table(size_t rows, size_t columns) {
  size_t count = allocator_size_multiply(rows, columns);
  return allocator_allocate(count, sizeof(double));
}

/**
 * Allocate a table as allocator_allocate_double_table() does, with every value 0.
 *
 * @param size_t rows
 *   The number of rows. 0 is refused.
 * @param size_t columns
 *   The number of columns. 0 is refused.
 *
 * @return double*
 *   The table, or NULL as there.
 */
static inline double* allocator_allocate_zeroed_double_table(size_t rows, size_t columns) {
  size_t count = allocator_size_multiply(rows, columns);
  return allocator_allocate_zeroed(count, sizeof(double));
}

/**
 * Allocate a table of size_t, whose values nobody has set yet. It is laid out as the one of
 * allocator_allocate_double_table().
 *
 * @param size_t rows
 *   The number of rows. 0 is refused.
 * @param size_t columns
 *   The number of columns. 0 is refused.
 *
 * @return size_t*
 *   The table, one block that allocator_free() frees. NULL when a number is 0, the table doesn't
 *   fit into a size_t, or there is no memory left.
 */
static inline size_t* allocator_allocate_size_t_table(size_t rows, size_t columns) {
  size_t count = allocator_size_multiply(rows, columns);
  return allocator_allocate(count, sizeof(size_t));
}

/**
 * Allocate a table as allocator_allocate_size_t_table() does, with every value 0.
 *
 * @param size_t rows
 *   The number of rows. 0 is refused.
 * @param size_t columns
 *   The number of columns. 0 is refused.
 *
 * @return size_t*
 *   The table, or NULL as there.
 */
static inline size_t* allocator_allocate_zeroed_size_t_table(size_t rows, size_t columns) {
  size_t count = allocator_size_multiply(rows, columns);
  return allocator_allocate_zeroed(count, sizeof(size_t));
}

#endif // ALLOCATOR_H
