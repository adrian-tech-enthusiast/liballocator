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
 * @file pool_calls.c
 * @brief Random calls in three pools behind each other, compared with a list of owners.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <prng.h>
#include "../include/allocator_pool.h"
#include "marked_block.h"
#include "pool_calls.h"

/**
 * The pools behind each other, and the blocks of each one.
 */
#define POOL_COUNT 3
#define BLOCK_COUNT 40

/**
 * Those who ask for blocks: more than all pools have, so that each pool gets empty.
 */
#define OWNER_COUNT 240

/**
 * The size of the largest blocks.
 */
#define LARGEST_BLOCK 256

/**
 * The size of the blocks of each pool.
 */
static const size_t block_sizes[POOL_COUNT] = {16, 64, LARGEST_BLOCK};

/**
 * How large the requests are at most: a quarter of them for each pool, and a quarter
 * with some that are too large for all.
 */
static const size_t request_limits[POOL_COUNT + 1] = {16, 64, LARGEST_BLOCK, LARGEST_BLOCK + 24};

/**
 * The three pools, and what the test knows about them without asking them.
 */
struct three_pools {

  /**
   * The arrays of the pools.
   *
   * @var _Alignas(max_align_t) unsigned char memory[POOL_COUNT][BLOCK_COUNT * LARGEST_BLOCK].
   */
  _Alignas(max_align_t) unsigned char memory[POOL_COUNT][BLOCK_COUNT * LARGEST_BLOCK];

  /**
   * The pools, from the smallest blocks to the largest.
   *
   * @var struct allocator_pool pools[POOL_COUNT].
   */
  struct allocator_pool pools[POOL_COUNT];

  /**
   * The first pool, which gets every request.
   *
   * @var struct allocator functions.
   */
  struct allocator functions;

  /**
   * True for each block that somebody owns.
   *
   * @var bool is_owned[POOL_COUNT][BLOCK_COUNT].
   */
  bool is_owned[POOL_COUNT][BLOCK_COUNT];

  /**
   * How many blocks of each pool are owned.
   *
   * @var size_t owned_count[POOL_COUNT].
   */
  size_t owned_count[POOL_COUNT];

  /**
   * The most that were owned at the same time.
   *
   * @var size_t most_owned[POOL_COUNT].
   */
  size_t most_owned[POOL_COUNT];
};

/**
 * Which block of which pool an address is.
 */
struct block_place {

  /**
   * The pool; POOL_COUNT when no block of a pool starts there.
   *
   * @var size_t pool_index.
   */
  size_t pool_index;

  /**
   * The number of the block in its pool.
   *
   * @var size_t block_index.
   */
  size_t block_index;
};

/**
 * Start the pools, each one with the next one behind it.
 *
 * @param struct three_pools *all
 *   The pools, with 0 in every byte.
 *
 * @return bool
 *   True when all of them started.
 */
static bool start_pools(struct three_pools *all) {
  bool is_started = true;

  // From the largest blocks to the smallest: each pool has to know the next one.
  for (size_t left_count = POOL_COUNT; left_count > 0; left_count--) {
    size_t i = left_count - 1;
    is_started = is_started && allocator_pool_start(&all->pools[i], block_sizes[i], all->memory[i], BLOCK_COUNT * block_sizes[i]) == ALLOCATOR_OK;
    if (left_count < POOL_COUNT) {
      is_started = is_started && allocator_pool_set_larger(&all->pools[i], &all->functions) == ALLOCATOR_OK;
    }
    all->functions = allocator_pool_functions(&all->pools[i]);
  }
  return is_started;
}

/**
 * Find the pool that has to give a block for a request.
 *
 * @param size_t size
 *   The size in bytes.
 *
 * @return size_t
 *   The first pool with blocks that are large enough; POOL_COUNT when there is none.
 */
static size_t find_pool(size_t size) {
  size_t pool_index = 0;
  while (pool_index < POOL_COUNT && size > block_sizes[pool_index]) {
    pool_index++;
  }
  return pool_index;
}

/**
 * Find a block among all blocks of the pools.
 *
 * @param const struct three_pools *all
 *   The pools.
 * @param const unsigned char *bytes
 *   The block.
 *
 * @return struct block_place
 *   Its place, or POOL_COUNT as the pool.
 */
static struct block_place find_place(const struct three_pools *all, const unsigned char *bytes) {
  struct block_place place = {.pool_index = 0, .block_index = 0};
  while (place.pool_index < POOL_COUNT) {
    if (all->memory[place.pool_index] + place.block_index * block_sizes[place.pool_index] == bytes) {
      return place;
    }
    place.block_index++;
    if (place.block_index == BLOCK_COUNT) {
      place.block_index = 0;
      place.pool_index++;
    }
  }
  return place;
}

/**
 * Give a block an owner, and count it.
 *
 * @param struct three_pools *all
 *   The pools.
 * @param struct block_place place
 *   The block, which nobody owns.
 */
static void add_owned_block(struct three_pools *all, struct block_place place) {
  size_t pool_index = place.pool_index;
  all->is_owned[pool_index][place.block_index] = true;
  all->owned_count[pool_index]++;
  if (all->owned_count[pool_index] > all->most_owned[pool_index]) {
    all->most_owned[pool_index] = all->owned_count[pool_index];
  }
}

/**
 * Take the owner of a block away.
 *
 * @param struct three_pools *all
 *   The pools.
 * @param const unsigned char *bytes
 *   The block, which somebody owns.
 */
static void remove_owned_block(struct three_pools *all, const unsigned char *bytes) {
  struct block_place place = find_place(all, bytes);
  if (place.pool_index < POOL_COUNT) {
    all->is_owned[place.pool_index][place.block_index] = false;
    all->owned_count[place.pool_index]--;
  }
}

/**
 * Compare the answer to a request with the owners, and give a new block to its owner.
 *
 * @param struct three_pools *all
 *   The pools.
 * @param const unsigned char *bytes
 *   The answer: a block, or NULL.
 * @param size_t size
 *   What was asked for.
 *
 * @return size_t
 *   0 when it is the right answer: a block that nobody owns, from the pool that fits, or
 *   NULL when that one is empty. Otherwise 1.
 */
static size_t check_answer(struct three_pools *all, const unsigned char *bytes, size_t size) {
  size_t expected_pool = find_pool(size);
  bool has_block = expected_pool < POOL_COUNT && all->owned_count[expected_pool] < BLOCK_COUNT;
  if (bytes == NULL) {
    return has_block ? 1 : 0;
  }
  struct block_place place = find_place(all, bytes);
  if (!has_block || place.pool_index != expected_pool) {
    return 1;
  }
  if (all->is_owned[place.pool_index][place.block_index]) {
    return 1;
  }
  add_owned_block(all, place);
  return 0;
}

/**
 * Let an owner without a block ask for one.
 *
 * @param struct three_pools *all
 *   The pools.
 * @param struct marked_block *owner
 *   The owner.
 * @param size_t size
 *   The size in bytes.
 * @param unsigned char mark
 *   What each byte of the block holds from now on.
 *
 * @return size_t
 *   1 when the answer is wrong; otherwise 0.
 */
static size_t allocate_block(struct three_pools *all, struct marked_block *owner, size_t size, unsigned char mark) {
  unsigned char *bytes = all->functions.allocate(size, all->functions.context);
  size_t wrong_count = check_answer(all, bytes, size);
  if (bytes != NULL) {
    wrong_count += renew_marked_block(owner, bytes, size, mark);
  }
  return wrong_count;
}

/**
 * Look at the answer for a block that has to move: to a larger one, or nowhere when none
 * is free.
 *
 * @param struct three_pools *all
 *   The pools.
 * @param struct marked_block *owner
 *   The owner, with the old block.
 * @param unsigned char *bytes
 *   The answer: the new block, or NULL.
 * @param size_t size
 *   The new size in bytes.
 *
 * @return size_t
 *   The number of wrong answers and bytes.
 */
static size_t move_block(struct three_pools *all, struct marked_block *owner, unsigned char *bytes, size_t size) {
  // The old block is freed after the new one was given, so both were in use at once.
  size_t wrong_count = check_answer(all, bytes, size);
  if (bytes == NULL) {
    return wrong_count + count_wrong_bytes(owner);
  }
  remove_owned_block(all, owner->bytes);
  return wrong_count + renew_marked_block(owner, bytes, size, owner->mark);
}

/**
 * Let an owner ask for another size. The block has to stay when it is large enough.
 *
 * @param struct three_pools *all
 *   The pools.
 * @param struct marked_block *owner
 *   The owner, who has a block.
 * @param size_t size
 *   The new size in bytes.
 *
 * @return size_t
 *   The number of wrong answers and bytes.
 */
static size_t resize_block(struct three_pools *all, struct marked_block *owner, size_t size) {
  struct block_place place = find_place(all, owner->bytes);
  bool is_large_enough = place.pool_index < POOL_COUNT && size <= block_sizes[place.pool_index];
  unsigned char *bytes = all->functions.resize(owner->bytes, size, all->functions.context);
  if (!is_large_enough) {
    return move_block(all, owner, bytes, size);
  }
  if (bytes != owner->bytes) {
    return 1;
  }
  return renew_marked_block(owner, bytes, size, owner->mark);
}

/**
 * Let an owner free the block.
 *
 * @param struct three_pools *all
 *   The pools.
 * @param struct marked_block *owner
 *   The owner, who has a block.
 *
 * @return size_t
 *   The number of wrong bytes in it.
 */
static size_t free_block(struct three_pools *all, struct marked_block *owner) {
  size_t wrong_count = count_wrong_bytes(owner);
  remove_owned_block(all, owner->bytes);
  all->functions.release(owner->bytes, all->functions.context);
  owner->bytes = NULL;
  owner->size = 0;
  return wrong_count;
}

/**
 * Let an owner make one call by chance.
 *
 * @param struct three_pools *all
 *   The pools.
 * @param struct marked_block *owner
 *   The owner, with a block or without.
 * @param struct prng *prng
 *   Where the chance comes from.
 *
 * @return size_t
 *   The number of wrong answers and bytes.
 */
static size_t make_random_call(struct three_pools *all, struct marked_block *owner, struct prng *prng) {
  size_t limit_index = (size_t)prng_next_below(prng, POOL_COUNT + 1);
  size_t size = (size_t)prng_next_below(prng, request_limits[limit_index]) + 1;
  if (owner->bytes == NULL) {
    unsigned char mark = (unsigned char)prng_next_below(prng, 256);
    return allocate_block(all, owner, size, mark);
  }
  uint64_t choice = prng_next_below(prng, 2);
  if (choice == 0) {
    return resize_block(all, owner, size);
  }
  return free_block(all, owner);
}

/**
 * Compare the counts of a pool, and take each of its blocks at the end. The pool has to
 * have been empty once, or the calls have shown too little.
 *
 * @param struct three_pools *all
 *   The pools, with every block free.
 * @param size_t pool_index
 *   Which one it is.
 *
 * @return size_t
 *   The number of wrong answers.
 */
static size_t check_end(struct three_pools *all, size_t pool_index) {
  size_t needed_blocks = allocator_pool_needed_blocks(&all->pools[pool_index]);
  size_t block_count = allocator_pool_capacity(&all->pools[pool_index]);
  bool is_right_count = needed_blocks == BLOCK_COUNT && block_count == BLOCK_COUNT;
  bool was_empty = (all->most_owned[pool_index] == BLOCK_COUNT);
  size_t wrong_count = (is_right_count && was_empty) ? 0 : 1;

  // One request more than there are blocks: the last one gets nothing.
  for (size_t i = 0; i <= BLOCK_COUNT; i++) {
    const unsigned char *bytes = all->functions.allocate(block_sizes[pool_index], all->functions.context);
    wrong_count += check_answer(all, bytes, block_sizes[pool_index]);
  }
  return wrong_count;
}

/** {@inheritdoc} */
size_t run_pool_calls(uint64_t seed, size_t step_count) {
  struct three_pools all = {.owned_count = {0}};
  struct marked_block owners[OWNER_COUNT] = {{NULL, 0, 0}};
  struct prng *prng = prng_create(seed);
  if (prng == NULL) {
    return 1;
  }
  bool is_started = start_pools(&all);
  size_t wrong_count = is_started ? 0 : 1;
  for (size_t step = 0; step < step_count; step++) {
    struct marked_block *owner = &owners[prng_next_below(prng, OWNER_COUNT)];
    wrong_count += make_random_call(&all, owner, prng);
  }
  prng_destroy(prng);
  for (size_t i = 0; i < OWNER_COUNT; i++) {
    if (owners[i].bytes != NULL) {
      wrong_count += free_block(&all, &owners[i]);
    }
  }
  for (size_t i = 0; i < POOL_COUNT; i++) {
    wrong_count += check_end(&all, i);
  }
  return wrong_count;
}
