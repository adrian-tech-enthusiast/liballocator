/**
 * @file capacity.h
 * @brief How an array grows, for the library only.
 */

#ifndef CAPACITY_H
#define CAPACITY_H

#include <stddef.h>

/**
 * Give the capacity that a full array gets next.
 *
 * @param size_t capacity
 *   How many items it has room for now, or 0.
 *
 * @return size_t
 *   Twice as many, or 16 for the first block; SIZE_MAX when that doesn't fit.
 */
size_t allocator_internal_next_capacity(size_t capacity);

#endif // CAPACITY_H
