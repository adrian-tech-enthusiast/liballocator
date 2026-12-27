/**
 * @file allocator_overlap.c
 * @brief Tell whether two blocks of memory share a byte.
 */

#include <stdint.h>
#include "../include/allocator.h"

/**
 * Tell whether an address is that of a byte of a block.
 *
 * @param const void *block
 *   The block.
 * @param size_t size
 *   Its bytes.
 * @param const void *address
 *   The address.
 *
 * @return int
 *   1 when it is; otherwise 0.
 */
static int block_holds_address(const void *block, size_t size, const void *address) {
  // For an address below the block, the difference goes round to a very large number.
  uintptr_t distance = (uintptr_t)address - (uintptr_t)block;
  return distance < size;
}

/** {@inheritdoc} */
int allocator_blocks_overlap(const void *first, size_t first_size, const void *second, size_t second_size) {
  if (first == NULL || second == NULL) {
    return 0;
  }
  if (first_size == 0 || second_size == 0) {
    return 0;
  }

  // When they share a byte, the one that begins later begins inside the other.
  return block_holds_address(first, first_size, second) || block_holds_address(second, second_size, first);
}
