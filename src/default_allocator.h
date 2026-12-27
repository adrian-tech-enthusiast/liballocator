#ifndef DEFAULT_ALLOCATOR_H
#define DEFAULT_ALLOCATOR_H

/**
 * @file default_allocator.h
 * @brief The allocator of a program that sets none, for the library only.
 */

#include "../include/allocator.h"

/**
 * Give the allocator of a program that sets none.
 *
 * @return const struct allocator*
 *   malloc(), realloc() and free(). In a build with ALLOCATOR_WITHOUT_MALLOC,
 *   one that never gives a block, and has no functions to resize or free one.
 */
const struct allocator *allocator_default(void);

#endif // DEFAULT_ALLOCATOR_H
