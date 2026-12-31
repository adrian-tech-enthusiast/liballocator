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
 * @file default_allocator.h
 * @brief The allocator of a program that sets none: malloc(), or nothing in a build without it. It
 *   is for the sources of both libraries.
 */

#ifndef DEFAULT_ALLOCATOR_H
#define DEFAULT_ALLOCATOR_H

#include <stdlib.h>
#include "../include/allocator_type.h"

#ifdef ALLOCATOR_WITHOUT_MALLOC

/**
 * Give no block: there is none until the program sets its own allocator.
 *
 * @param size_t size
 *   Not used.
 * @param void *context
 *   Not used.
 *
 * @return void*
 *   NULL.
 */
static inline void* allocator_internal_allocate_nothing(size_t size, void *context) {
  (void)size;
  (void)context;
  return NULL;
}

/**
 * Give no block of another size. An address that somebody hands in was never a block.
 *
 * @param void *block
 *   Not used.
 * @param size_t size
 *   Not used.
 * @param void *context
 *   Not used.
 *
 * @return void*
 *   NULL.
 */
static inline void* allocator_internal_resize_nothing(void *block, size_t size, void *context) {
  (void)block;
  (void)size;
  (void)context;
  return NULL;
}

/**
 * Free nothing, for the same reason.
 *
 * @param void *block
 *   Not used.
 * @param void *context
 *   Not used.
 */
static inline void allocator_internal_free_nothing(void *block, void *context) {
  (void)block;
  (void)context;
}

/**
 * Give the allocator of a program that sets none.
 *
 * @return const struct allocator*
 *   One that never gives a block, and does nothing with an address that it gets.
 */
static inline const struct allocator* allocator_internal_default(void) {
  static const struct allocator functions = {.allocate = allocator_internal_allocate_nothing, .resize = allocator_internal_resize_nothing, .release = allocator_internal_free_nothing, .context = NULL};
  return &functions;
}

/**
 * Give the source of an allocator for which the program names none.
 *
 * @return const struct allocator*
 *   NULL: the default has no block to give.
 */
static inline const struct allocator* allocator_internal_default_source(void) {
  return NULL;
}

#else

/**
 * Allocate a block with malloc().
 *
 * @param size_t size
 *   The size in bytes.
 * @param void *context
 *   Not used.
 *
 * @return void*
 *   The block, or NULL.
 */
static inline void* allocator_internal_allocate_with_malloc(size_t size, void *context) {
  (void)context;
  return malloc(size);
}

/**
 * Give a block another size with realloc().
 *
 * @param void *block
 *   The block.
 * @param size_t size
 *   The new size in bytes.
 * @param void *context
 *   Not used.
 *
 * @return void*
 *   The block, or NULL, and then the old one is as it was.
 */
static inline void* allocator_internal_resize_with_realloc(void *block, size_t size, void *context) {
  (void)context;
  return realloc(block, size);
}

/**
 * Free a block with free().
 *
 * @param void *block
 *   The block.
 * @param void *context
 *   Not used.
 */
static inline void allocator_internal_free_with_free(void *block, void *context) {
  (void)context;
  free(block);
}

/**
 * Give the allocator of a program that sets none.
 *
 * @return const struct allocator*
 *   malloc(), realloc() and free().
 */
static inline const struct allocator* allocator_internal_default(void) {
  static const struct allocator functions = {.allocate = allocator_internal_allocate_with_malloc, .resize = allocator_internal_resize_with_realloc, .release = allocator_internal_free_with_free, .context = NULL};
  return &functions;
}

/**
 * Give the source of an allocator for which the program names none.
 *
 * @return const struct allocator*
 *   The default.
 */
static inline const struct allocator* allocator_internal_default_source(void) {
  return allocator_internal_default();
}

#endif // ALLOCATOR_WITHOUT_MALLOC

#endif // DEFAULT_ALLOCATOR_H
