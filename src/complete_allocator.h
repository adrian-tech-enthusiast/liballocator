#ifndef COMPLETE_ALLOCATOR_H
#define COMPLETE_ALLOCATOR_H

#include "../include/allocator.h"

/**
 * Tell whether an allocator can be used.
 *
 * @param const struct allocator *allocator
 *   The allocator, or NULL.
 *
 * @return int
 *   1 when it is there and has all three functions; otherwise 0.
 */
int allocator_is_complete(const struct allocator *allocator);

#endif // COMPLETE_ALLOCATOR_H
