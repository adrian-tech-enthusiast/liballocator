#ifndef CHOSEN_ALLOCATOR_H
#define CHOSEN_ALLOCATOR_H

#include "../include/allocator.h"

/**
 * Give the allocator that the test program sets, once, at its start. It hands
 * each call on to the one that a test has chosen. So one program tests several.
 *
 * @return const struct allocator*
 *   The allocator.
 */
const struct allocator *chosen_allocator(void);

/**
 * Give C's own three functions as an allocator. The test program calls them
 * itself, so its tests also run with a library that was built without malloc().
 *
 * @return const struct allocator*
 *   The allocator.
 */
const struct allocator *plain_allocator(void);

/**
 * Choose where the blocks come from. Every block of the last one has to be
 * freed before.
 *
 * @param const struct allocator *allocator
 *   The allocator, which is copied, or NULL for plain_allocator().
 */
void choose_allocator(const struct allocator *allocator);

#endif // CHOSEN_ALLOCATOR_H
