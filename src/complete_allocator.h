/**
 * @file complete_allocator.h
 * @brief Whether an allocator can be used, and whether it can stand behind another one,
 *   for the library only.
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
int allocator_is_complete(const struct allocator *allocator);

/**
 * Give an allocator that can't be used, for a call with NULL in place of one.
 *
 * @return struct allocator
 *   The allocator, without a function.
 */
struct allocator allocator_without_functions(void);

/**
 * Tell whether an allocator can stand behind another one, which hands its calls on. One
 * that stands behind itself would ask itself without end.
 *
 * @param const struct allocator *allocator
 *   The allocator, or NULL.
 * @param const struct allocator *front
 *   The one that hands its calls on.
 *
 * @return int
 *   1 when it can be used and isn't the one before it; otherwise 0.
 */
int allocator_can_stand_behind(const struct allocator *allocator, const struct allocator *front);

/**
 * Give the source of an allocator that stands before another one.
 *
 * @param const struct allocator *source
 *   What the program gave, or NULL for the allocator of a program that sets none.
 * @param const struct allocator *front
 *   The allocator that hands its calls on to the source.
 *
 * @return const struct allocator*
 *   The source; NULL when it can't stand behind that one, or when it lacks a function, as
 *   the one of a build without malloc() does.
 */
const struct allocator *allocator_source_or_default(const struct allocator *source, const struct allocator *front);

#endif // COMPLETE_ALLOCATOR_H
