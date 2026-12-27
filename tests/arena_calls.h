#ifndef ARENA_CALLS_H
#define ARENA_CALLS_H

/**
 * @file arena_calls.h
 * @brief Random calls in arenas that are just as large as they need.
 */

#include <stddef.h>

/**
 * Make random calls in a large arena, and again in arrays of exactly the size that it
 * names, at each of 16 addresses.
 *
 * @return size_t
 *   The number of bytes that were wrong, and of blocks that weren't there.
 */
size_t run_arena_calls(void);

#endif // ARENA_CALLS_H
