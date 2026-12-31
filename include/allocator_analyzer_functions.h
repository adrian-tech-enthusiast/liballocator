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
 * @file allocator_analyzer_functions.h
 * @brief The functions of allocator.h that ask for a block or free one, in words that gcc's static
 *   analyzer knows.
 *
 * allocator.h includes this header in place of its own five functions when ALLOCATOR_FOR_ANALYZER
 * is set, and no program includes it itself: allocator_analyzer.h says how to use it. The functions
 * for one type call these five, so the analyzer sees through them too.
 */

#ifndef ALLOCATOR_ANALYZER_FUNCTIONS_H
#define ALLOCATOR_ANALYZER_FUNCTIONS_H

#include <stddef.h>
#include <stdlib.h>

/**
 * Allocate a block, as allocator.h says.
 *
 * @param size_t count
 *   The number of items.
 * @param size_t size
 *   The size of one item.
 *
 * @return void*
 *   The block, or NULL.
 */
static inline void* allocator_allocate(size_t count, size_t size) {
  return malloc(count * size);
}

/**
 * Allocate a block with every byte 0, as allocator.h says.
 *
 * @param size_t count
 *   The number of items.
 * @param size_t size
 *   The size of one item.
 *
 * @return void*
 *   The block, or NULL.
 */
static inline void* allocator_allocate_zeroed(size_t count, size_t size) {
  return calloc(count, size);
}

/**
 * Give a block another size, as allocator.h says.
 *
 * @param void *block
 *   The block, or NULL.
 * @param size_t count
 *   The number of items.
 * @param size_t size
 *   The size of one item.
 *
 * @return void*
 *   The block with its new size, or NULL.
 */
static inline void* allocator_resize(void *block, size_t count, size_t size) {
  // After realloc() with NULL, the analyzer takes NULL for freed, and calls the next such request a
  // double free.
  if (block == NULL) {
    return malloc(count * size);
  }
  return realloc(block, count * size);
}

/**
 * Make room for one more item in an array that grows, as allocator.h says.
 *
 * @param void *block
 *   The array, or NULL.
 * @param size_t count
 *   The number of items in it.
 * @param size_t *capacity
 *   How many items it has room for.
 * @param size_t size
 *   The size of one item.
 *
 * @return void*
 *   The array with room for one more item, or NULL.
 */
static inline void* allocator_make_room(void *block, size_t count, size_t *capacity, size_t size) {
  if (count < *capacity) {
    return block;
  }
  size_t new_capacity = (*capacity == 0) ? 16 : *capacity * 2;
  void *new_block = allocator_resize(block, new_capacity, size);
  if (new_block == NULL) {
    return NULL;
  }
  *capacity = new_capacity;
  return new_block;
}

/**
 * Free a block, as allocator.h says.
 *
 * @param void *block
 *   The block, or NULL.
 */
static inline void allocator_free(void *block) {
  free(block);
}

#endif // ALLOCATOR_ANALYZER_FUNCTIONS_H
