/**
 * @file complete_allocator.h
 * @brief Whether an allocator can be used, and which one stands behind another one, for the
 *   library only.
 */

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
int allocator_internal_is_complete(const struct allocator *allocator);

/**
 * Give an allocator that can't be used, for a call with NULL in place of one.
 *
 * @return struct allocator
 *   The allocator, without a function.
 */
struct allocator allocator_internal_without_functions(void);

/**
 * Give the source of an allocator that stands before another one.
 *
 * @param const struct allocator *source
 *   What the program gave, or NULL for the allocator of a program that sets none.
 * @param const struct allocator *front
 *   The allocator that hands its calls on to the source.
 *
 * @return const struct allocator*
 *   The source; NULL when it can't stand behind that one, when it lacks a function, or when
 *   the program names none in a build without malloc().
 */
const struct allocator* allocator_internal_source_or_default(const struct allocator *source, const struct allocator *front);

#endif // COMPLETE_ALLOCATOR_H
