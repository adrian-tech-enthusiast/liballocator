#include <stdint.h>
#include <stdlib.h>
#include "../include/allocator.h"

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
void *allocator_allocate(size_t count, size_t size) {
  if (!is_valid_size(count, size)) {
    return NULL;
  }
  return malloc(count * size);
}

/** {@inheritdoc} */
void *allocator_resize(void *block, size_t count, size_t size) {
  if (!is_valid_size(count, size)) {
    return NULL;
  }
  return realloc(block, count * size);
}

/** {@inheritdoc} */
void allocator_free(void *block) {
  free(block);
}
