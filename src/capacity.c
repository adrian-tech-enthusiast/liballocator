/**
 * @file capacity.c
 * @brief The steps in which an array grows.
 */

#include "../include/allocator_size.h"
#include "capacity.h"

/**
 * How many items the first block has room for.
 */
#define FIRST_CAPACITY 16

/** {@inheritdoc} */
size_t allocator_internal_next_capacity(size_t capacity) {
  if (capacity == 0) {
    return FIRST_CAPACITY;
  }
  return allocator_size_multiply(capacity, 2);
}
