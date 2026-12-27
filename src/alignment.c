/**
 * @file alignment.c
 * @brief The first place in an array of the program where a block may start. The arena and the pool
 *   ask for it.
 */

#include <stdint.h>
#include "alignment.h"

/** {@inheritdoc} */
size_t allocator_internal_skipped_size(const void *memory) {
  size_t unaligned_size = (uintptr_t)memory % ALLOCATOR_ALIGNMENT;
  return (ALLOCATOR_ALIGNMENT - unaligned_size) % ALLOCATOR_ALIGNMENT;
}
