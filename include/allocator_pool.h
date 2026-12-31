/*
  +----------------------------------------------------------------------+
  | Copyright 2026 Adrián Morelos                                        |
  +----------------------------------------------------------------------+
  | This source file is subject to the Apache License 2.0 that is        |
  | bundled with this package in the file LICENSE, and is available      |
  | through the World Wide Web at                                        |
  | <https://www.apache.org/licenses/LICENSE-2.0>.                       |
  |                                                                      |
  | SPDX-License-Identifier: Apache-2.0                                  |
  +----------------------------------------------------------------------+
  | Author: Adrián Morelos <https://github.com/adrian-tech-enthusiast>   |
  +----------------------------------------------------------------------+
*/

/**
 * @file allocator_pool.h
 * @brief An allocator that hands out blocks of one size from an array.
 *
 * It is for a program that has to know how long each call takes at most, and for
 * a device without malloc(). A block is given and freed in the same few steps,
 * however many there are, without a loop.
 *
 * - Several sizes take several pools, one behind the other, from the smallest
 *   blocks to the largest. A request goes to the first one whose blocks are large
 *   enough. README.md shows how.
 * - An empty pool gives nothing, also when the next one has blocks left. So
 *   each pool can be planned alone: small requests never use up the large blocks.
 * - One thread at a time. Nothing here waits for another thread, as with
 *   allocator_arena.h.
 * - It can't see a wrong address. A block that is freed twice is given to two
 *   owners later, and an address inside a block is taken for a block. A block from
 *   elsewhere goes to the larger allocator. Without one, it isn't freed, and gets no
 *   other size. A strict allocator in front of the pool finds all three mistakes:
 *   allocator_strict.h.
 * - It hides mistakes. AddressSanitizer and Valgrind see one array. Look for
 *   such mistakes without the pool.
 * - The rule about types is broken, as allocator_arena.h explains.
 * - What NULL and SIZE_MAX mean stands in allocator_type.h, for all headers.
 *
 * @see https://arxiv.org/abs/2210.16471
 *   Ben Kenwright, "Fast Efficient Fixed-Size Memory Pool: No Loops and No
 *   Overhead", 2022. The list of free blocks inside themselves is from there, and
 *   that the start doesn't touch the blocks. Here a new block is only taken when no
 *   freed one is left. The alignment and the pools behind each other are not from
 *   there.
 */

#ifndef ALLOCATOR_POOL_H
#define ALLOCATOR_POOL_H

#include <stddef.h>
#include "allocator_status_codes.h"
#include "allocator_type.h"

/**
 * A pool. The program declares one, and it has to stay as long as the program uses
 * memory. Its fields are for the library only.
 */
struct allocator_pool {

  /**
   * The first block, aligned for every type.
   *
   * @var unsigned char *memory.
   */
  unsigned char *memory;

  /**
   * The largest request that the pool gives, in bytes.
   *
   * @var size_t largest_request.
   */
  size_t largest_request;

  /**
   * How far the start of a block is from the start of the next one, in bytes.
   *
   * @var size_t block_size.
   */
  size_t block_size;

  /**
   * How many blocks the array holds.
   *
   * @var size_t block_count.
   */
  size_t block_count;

  /**
   * How many of them were ever given. Those behind them were never touched.
   *
   * @var size_t given_count.
   */
  size_t given_count;

  /**
   * The block that was freed last, or NULL. It holds the address of the one before
   * it, and so on.
   *
   * @var void *free_block.
   */
  void *free_block;

  /**
   * Gets the requests that are too large. Without functions, they fail.
   *
   * @var struct allocator larger.
   */
  struct allocator larger;
};

/**
 * Start a pool, with all of its blocks free. A request above the size of its blocks
 * fails, unless allocator_pool_set_larger() names an allocator for it.
 *
 * Start it again only when none of its blocks is in use: it gives each one anew.
 *
 * @param struct allocator_pool *pool
 *   The pool.
 * @param size_t block_size
 *   The largest request that the pool gives, in bytes. 0 is refused.
 * @param void *memory
 *   The array, which may start at any address. It has to stay as long as the
 *   program uses memory, and nobody else may write to it.
 * @param size_t size
 *   Its size in bytes. Each block takes block_size bytes, rounded up to a multiple
 *   of the alignment, _Alignof(max_align_t): 16 on a 64-bit PC. An array that
 *   doesn't start at such a multiple loses the bytes before the first one.
 *
 * @return enum allocator_status
 *   ALLOCATOR_OK when it is started. ALLOCATOR_BAD_ARGUMENT when the pool or the array is NULL,
 *   when the blocks have no bytes, or when the array is too small for one of them.
 */
enum allocator_status allocator_pool_start(struct allocator_pool *pool, size_t block_size, void *memory, size_t size);

/**
 * Start a pool, and set it as the allocator of the program: every block comes from it from now on.
 * With several pools, call it for the one with the smallest blocks, and then
 * allocator_pool_set_larger().
 *
 * @param struct allocator_pool *pool
 *   The pool.
 * @param size_t block_size
 *   The largest request that the pool gives, in bytes. 0 is refused.
 * @param void *memory
 *   The array, as for allocator_pool_start().
 * @param size_t size
 *   Its size in bytes.
 *
 * @return enum allocator_status
 *   ALLOCATOR_OK when it is set. ALLOCATOR_BAD_ARGUMENT in the cases of allocator_pool_start(), and
 *   ALLOCATOR_TOO_LATE when an allocator is set or a block was asked for already.
 */
enum allocator_status allocator_pool_install(struct allocator_pool *pool, size_t block_size, void *memory, size_t size);

/**
 * Set the allocator that gets each request above the size of the pool's blocks: the
 * next pool, or any other one. It is set once, before the pool gives its first block,
 * because a block has to go back to the allocator that gave it.
 *
 * It sees a row of pools to its end, but not through another allocator between two of
 * them. So start the last allocator of a row first.
 *
 * @param struct allocator_pool *pool
 *   The pool, which was started.
 * @param const struct allocator *larger
 *   The allocator, which is copied.
 *
 * @return enum allocator_status
 *   ALLOCATOR_OK when it is set. ALLOCATOR_BAD_ARGUMENT when it is NULL or lacks a function, or
 *   when it is the pool itself or a pool whose larger requests come back to this one.
 *   ALLOCATOR_TOO_LATE when another one is set, or when the pool has given a block.
 */
enum allocator_status allocator_pool_set_larger(struct allocator_pool *pool, const struct allocator *larger);

/**
 * Give a pool as an allocator, for allocator_set(), or for the pool with smaller blocks, which
 * takes it as its larger one.
 *
 * A block that gets another size stays where it is when the new size fits.
 * Otherwise it moves to a larger one, and at most block_size bytes are copied. It
 * never moves to a smaller one.
 *
 * @param struct allocator_pool *pool
 *   The pool, which was started.
 *
 * @return struct allocator
 *   The allocator.
 */
struct allocator allocator_pool_functions(struct allocator_pool *pool);

/**
 * Tell how many blocks the array of a pool holds.
 *
 * @param const struct allocator_pool *pool
 *   The pool.
 *
 * @return size_t
 *   The number of blocks, in use or not. Those of the larger one don't count.
 */
size_t allocator_pool_capacity(const struct allocator_pool *pool);

/**
 * Tell how many blocks of a pool were in use at the same time, at most: that many
 * are enough for the same calls.
 *
 * @param const struct allocator_pool *pool
 *   The pool.
 *
 * @return size_t
 *   The number of blocks. Those of the larger one don't count.
 */
size_t allocator_pool_needed_blocks(const struct allocator_pool *pool);

#endif // ALLOCATOR_POOL_H
