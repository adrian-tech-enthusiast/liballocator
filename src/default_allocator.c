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
 * @file default_allocator.c
 * @brief The allocator of a program that sets none: malloc(), or nothing in a build without it.
 */

#include <stdlib.h>
#include "default_allocator.h"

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
static void* allocate_nothing(size_t size, void *context) {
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
static void* resize_nothing(void *block, size_t size, void *context) {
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
static void free_nothing(void *block, void *context) {
  (void)block;
  (void)context;
}

/**
 * The default of a device without malloc().
 */
static const struct allocator default_allocator = {.allocate = allocate_nothing, .resize = resize_nothing, .release = free_nothing, .context = NULL};

/**
 * It gives no block, so nothing can stand before it.
 */
static const struct allocator *const default_source = NULL;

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
static void* allocate_with_malloc(size_t size, void *context) {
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
static void* resize_with_realloc(void *block, size_t size, void *context) {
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
static void free_with_free(void *block, void *context) {
  (void)context;
  free(block);
}

/**
 * C's own three functions.
 */
static const struct allocator default_allocator = {.allocate = allocate_with_malloc, .resize = resize_with_realloc, .release = free_with_free, .context = NULL};

/**
 * They can stand behind any other allocator.
 */
static const struct allocator *const default_source = &default_allocator;

#endif // ALLOCATOR_WITHOUT_MALLOC

/** {@inheritdoc} */
const struct allocator* allocator_internal_default(void) {
  return &default_allocator;
}

/** {@inheritdoc} */
const struct allocator* allocator_internal_default_source(void) {
  return default_source;
}
