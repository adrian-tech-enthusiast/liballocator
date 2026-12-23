#include <stdlib.h>
#include "chosen_allocator.h"

/**
 * Where the blocks come from. Without a function, from C's own.
 */
static struct allocator choice = {NULL, NULL, NULL, NULL};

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
  if (choice.allocate == NULL) {
    return malloc(size);
  }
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
  if (choice.resize == NULL) {
    return realloc(block, size);
  }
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
  if (choice.free == NULL) {
    free(block);
    return;
  }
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
void choose_allocator(const struct allocator *allocator) {
  static const struct allocator own_functions = {NULL, NULL, NULL, NULL};
  if (allocator == NULL) {
    choice = own_functions;
    return;
  }
  choice = *allocator;
}
