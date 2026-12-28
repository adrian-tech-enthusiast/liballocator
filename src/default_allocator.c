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
 * The default of a device without malloc(). Without a block, nobody resizes or
 * frees one.
 */
static const struct allocator default_allocator = {.allocate = allocate_nothing, .resize = NULL, .release = NULL, .context = NULL};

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

#endif // ALLOCATOR_WITHOUT_MALLOC

/** {@inheritdoc} */
const struct allocator* allocator_internal_default(void) {
  return &default_allocator;
}
