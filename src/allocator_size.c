/**
 * @file allocator_size.c
 * @brief Sums and products of sizes that become SIZE_MAX when they don't fit.
 */

#include <stdint.h>
#include "../include/allocator_size.h"

/** {@inheritdoc} */
size_t allocator_size_multiply(size_t first, size_t second) {
  if (second != 0 && first > SIZE_MAX / second) {
    return SIZE_MAX;
  }
  return first * second;
}

/** {@inheritdoc} */
size_t allocator_size_add(size_t first, size_t second) {
  if (first > SIZE_MAX - second) {
    return SIZE_MAX;
  }
  return first + second;
}
