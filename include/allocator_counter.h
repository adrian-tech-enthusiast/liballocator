/**
 * @file allocator_counter.h
 * @brief An allocator that counts, and that can make a chosen call fail.
 *
 * It stands before another allocator, its source, and hands each call on. So a
 * test sees whether a block is left, and what a program does when there is no
 * memory. A block is the source's own: nothing is added, and Valgrind sees which
 * bytes nobody set.
 *
 * The counts are right with several threads. A test that makes a call fail runs
 * on one thread, or another call would be the n-th each time.
 */

#ifndef ALLOCATOR_COUNTER_H
#define ALLOCATOR_COUNTER_H

#include "allocator_type.h"
#include <stdatomic.h>
#include <stddef.h>

/**
 * A counter. The program declares one, and it has to stay as long as the program
 * uses memory. Its fields are for the library only.
 */
struct allocator_counter {

  /**
   * Where the blocks come from.
   *
   * @var struct allocator source.
   */
  struct allocator source;

  /**
   * The blocks in use.
   *
   * @var atomic_size_t block_count.
   */
  atomic_size_t block_count;

  /**
   * The calls that asked for memory so far.
   *
   * @var atomic_size_t call_count.
   */
  atomic_size_t call_count;

  /**
   * The first call that fails, counted from the start.
   *
   * @var atomic_size_t first_failure.
   */
  atomic_size_t first_failure;

  /**
   * The last call that fails, or 0 when none does.
   *
   * @var atomic_size_t last_failure.
   */
  atomic_size_t last_failure;
};

/**
 * Start a counter, with nothing counted and no call that fails.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param const struct allocator *source
 *   Where the blocks come from, which is copied. NULL stands for malloc().
 *
 * @return int
 *   0 when it is started. 1 when the counter is NULL, when the source lacks a
 *   function, or when it is NULL in a build without malloc().
 */
int allocator_counter_start(struct allocator_counter *counter, const struct allocator *source);

/**
 * Give what allocator_set() needs to put a counter in place.
 *
 * @param struct allocator_counter *counter
 *   The counter, which was started.
 *
 * @return struct allocator
 *   The allocator.
 */
struct allocator allocator_counter_functions(struct allocator_counter *counter);

/**
 * Give the number of blocks in use. At the end of a program, it is what was
 * never freed.
 *
 * @param const struct allocator_counter *counter
 *   The counter.
 *
 * @return size_t
 *   The number of blocks.
 */
size_t allocator_counter_blocks(const struct allocator_counter *counter);

/**
 * Give the number of calls that asked for memory: for a new block or for another
 * size, also when they failed. A call that the library refuses for its size
 * never arrives here.
 *
 * @param const struct allocator_counter *counter
 *   The counter.
 *
 * @return size_t
 *   The number of calls.
 */
size_t allocator_counter_calls(const struct allocator_counter *counter);

/**
 * Make one later call fail, as if there were no memory left. It takes the place
 * of what was to fail before.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param size_t call_number
 *   Which one, counted from now on: 1 is the next call. With 0, no call fails.
 */
void allocator_counter_fail_once(struct allocator_counter *counter, size_t call_number);

/**
 * Make a later call fail, and all calls after it. It takes the place of what was
 * to fail before.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param size_t call_number
 *   The first one, counted from now on: 1 is the next call. With 0, no call
 *   fails.
 */
void allocator_counter_fail_from(struct allocator_counter *counter, size_t call_number);

/**
 * Make no call fail any more.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 */
void allocator_counter_fail_none(struct allocator_counter *counter);

#endif // ALLOCATOR_COUNTER_H
