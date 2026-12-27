/**
 * @file locked_arena.h
 * @brief An arena with a lock around it, for a program with several threads.
 */

#ifndef LOCKED_ARENA_H
#define LOCKED_ARENA_H

#include <threads.h>
#include "../include/allocator_arena.h"

/**
 * An arena for a program with several threads, as README.md shows it.
 */
struct locked_arena {

  /**
   * The arena's three functions.
   *
   * @var struct allocator arena.
   */
  struct allocator arena;

  /**
   * Held by the thread that is in the arena.
   *
   * @var mtx_t lock.
   */
  mtx_t lock;
};

/**
 * Give the allocator that takes the lock around each call.
 *
 * @param struct locked_arena *locked
 *   The arena with its lock, which was made with mtx_init().
 *
 * @return struct allocator
 *   The allocator.
 */
struct allocator locked_arena_functions(struct locked_arena *locked);

#endif // LOCKED_ARENA_H
