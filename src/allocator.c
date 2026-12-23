#include <stdatomic.h>
#include <stdint.h>
#include "../include/allocator.h"
#include "default_allocator.h"

/**
 * What the program gave to allocator_set(). Without a function, it set none.
 *
 * It is written once, before the first block and the first thread, and only
 * read from then on.
 */
static struct allocator own_allocator = {NULL, NULL, NULL, NULL};

/**
 * 1 from the first request or the first allocator on: no allocator can be set
 * any more.
 */
static atomic_int is_closed = 0;

/**
 * Give the allocator that is in use.
 *
 * @return const struct allocator*
 *   The program's own, or the default.
 */
static const struct allocator *current_allocator(void) {
  if (own_allocator.allocate != NULL) {
    return &own_allocator;
  }
  return allocator_default();
}

/**
 * Tell whether a block for some items can be asked for. An empty one can't: C
 * lets malloc(0) give NULL on one system and a block on another.
 *
 * @param size_t count
 *   The number of items.
 * @param size_t size
 *   The size of one item.
 *
 * @return int
 *   1 when neither is 0 and a size_t can hold their product; otherwise 0.
 */
static int is_valid_size(size_t count, size_t size) {
  if (count == 0 || size == 0) {
    return 0;
  }
  return count <= SIZE_MAX / size;
}

/** {@inheritdoc} */
int allocator_set(const struct allocator *allocator) {
  if (allocator == NULL || allocator->allocate == NULL) {
    return 1;
  }
  if (allocator->resize == NULL || allocator->free == NULL) {
    return 1;
  }

  // Only the first one to come closes it.
  int was_closed = atomic_exchange(&is_closed, 1);
  if (was_closed != 0) {
    return 1;
  }
  own_allocator = *allocator;
  return 0;
}

/** {@inheritdoc} */
void *allocator_allocate(size_t count, size_t size) {
  if (!is_valid_size(count, size)) {
    return NULL;
  }

  // Look first, and write only once: with a write in every call, the threads
  // would take the same bytes of memory from one another each time.
  int was_closed = atomic_load(&is_closed);
  if (was_closed == 0) {
    atomic_store(&is_closed, 1);
  }

  const struct allocator *allocator = current_allocator();
  return allocator->allocate(count * size, allocator->context);
}

/** {@inheritdoc} */
void *allocator_resize(void *block, size_t count, size_t size) {
  if (block == NULL) {
    return allocator_allocate(count, size);
  }
  if (!is_valid_size(count, size)) {
    return NULL;
  }
  const struct allocator *allocator = current_allocator();
  return allocator->resize(block, count * size, allocator->context);
}

/** {@inheritdoc} */
void allocator_free(void *block) {
  if (block == NULL) {
    return;
  }
  const struct allocator *allocator = current_allocator();
  allocator->free(block, allocator->context);
}
