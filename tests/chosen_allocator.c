#include <stdlib.h>
#include "chosen_allocator.h"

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
static void *allocate_plainly(size_t size, void *context) {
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
 *   The block, or NULL.
 */
static void *resize_plainly(void *block, size_t size, void *context) {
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
static void free_plainly(void *block, void *context) {
  (void)context;
  free(block);
}

/**
 * C's own functions.
 */
static const struct allocator plain = {allocate_plainly, resize_plainly, free_plainly, NULL};

/**
 * Where the blocks come from.
 */
static struct allocator choice = {allocate_plainly, resize_plainly, free_plainly, NULL};

/**
 * Hand a request for a block on.
 *
 * @param size_t size
 *   The size in bytes.
 * @param void *context
 *   Not used.
 *
 * @return void*
 *   The block, or NULL.
 */
static void *hand_on_allocate(size_t size, void *context) {
  (void)context;
  return choice.allocate(size, choice.context);
}

/**
 * Hand a request for another size on.
 *
 * @param void *block
 *   The block.
 * @param size_t size
 *   The new size in bytes.
 * @param void *context
 *   Not used.
 *
 * @return void*
 *   The block, or NULL.
 */
static void *hand_on_resize(void *block, size_t size, void *context) {
  (void)context;
  return choice.resize(block, size, choice.context);
}

/**
 * Hand a block on that is to be freed.
 *
 * @param void *block
 *   The block.
 * @param void *context
 *   Not used.
 */
static void hand_on_free(void *block, void *context) {
  (void)context;
  choice.free(block, choice.context);
}

/**
 * The allocator that hands on.
 */
static const struct allocator handing_on = {hand_on_allocate, hand_on_resize, hand_on_free, NULL};

/** {@inheritdoc} */
const struct allocator *chosen_allocator(void) {
  return &handing_on;
}

/** {@inheritdoc} */
const struct allocator *plain_allocator(void) {
  return &plain;
}

/** {@inheritdoc} */
void choose_allocator(const struct allocator *allocator) {
  if (allocator == NULL) {
    choice = plain;
    return;
  }
  choice = *allocator;
}
