/**
 * @file allocator_analyzer.h
 * @brief Show gcc's static analyzer what the functions of allocator.h do.
 *
 * gcc's analyzer knows malloc(), realloc() and free() by their names, and says
 * nothing about a leak behind other functions. This header is only for that
 * check, where it takes the place of allocator.h, as README.md shows. In a
 * program it would go around the library.
 */
#ifndef ALLOCATOR_ANALYZER_H
#define ALLOCATOR_ANALYZER_H

#include <stdlib.h>
#include <string.h>

/**
 * Tells allocator.h that its four functions for blocks stand here.
 */
#define ALLOCATOR_FOR_ANALYZER
#include "allocator.h"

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
static inline void *allocator_allocate(size_t count, size_t size) {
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
static inline void *allocator_allocate_zeroed(size_t count, size_t size) {
  void *block = malloc(count * size);
  if (block != NULL) {
    memset(block, 0, count * size);
  }
  return block;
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
static inline void *allocator_resize(void *block, size_t count, size_t size) {
  return realloc(block, count * size);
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

#endif // ALLOCATOR_ANALYZER_H
