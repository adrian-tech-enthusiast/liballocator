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
 * @file allocator_pool.c
 * @brief Blocks of one size in one array of the program, each found in one step.
 */

#include <stdint.h>
#include <string.h>
#include <num.h>
#include "../include/allocator_pool.h"
#include "alignment.h"
#include "complete_allocator.h"

/**
 * Tell whether a block is one of the pool's own.
 *
 * C compares two addresses only inside one array. So this compares the numbers
 * that stand for them.
 *
 * @param const struct allocator_pool *pool
 *   The pool.
 * @param const void *block
 *   The block.
 *
 * @return int
 *   1 when it is in the pool's array; otherwise 0.
 */
static int pool_is_own_block(const struct allocator_pool *pool, const void *block) {
  uintptr_t start = (uintptr_t)pool->memory;
  uintptr_t address = (uintptr_t)block;
  return address >= start && address - start < pool->block_count * pool->block_size;
}

/**
 * Ask the larger allocator for a block.
 *
 * @param const struct allocator_pool *pool
 *   The pool.
 * @param size_t size
 *   The size in bytes.
 *
 * @return void*
 *   The block, or NULL when it has none, or when there is no larger allocator.
 */
static void* pool_ask_larger(const struct allocator_pool *pool, size_t size) {
  if (pool->larger.allocate == NULL) {
    return NULL;
  }
  return pool->larger.allocate(size, pool->larger.context);
}

/**
 * Free a block that isn't one of the pool's own.
 *
 * @param const struct allocator_pool *pool
 *   The pool.
 * @param void *block
 *   The block. Without a larger allocator, it was never one, and nothing happens.
 */
static void pool_free_in_larger(const struct allocator_pool *pool, void *block) {
  if (pool->larger.release != NULL) {
    pool->larger.release(block, pool->larger.context);
  }
}

/**
 * Give a block that isn't one of the pool's own another size.
 *
 * @param const struct allocator_pool *pool
 *   The pool.
 * @param void *block
 *   The block.
 * @param size_t size
 *   The new size in bytes.
 *
 * @return void*
 *   The block, or NULL when the larger allocator has none, or when there is no larger
 *   allocator.
 */
static void* pool_resize_in_larger(const struct allocator_pool *pool, void *block, size_t size) {
  if (pool->larger.resize == NULL) {
    return NULL;
  }
  return pool->larger.resize(block, size, pool->larger.context);
}

/**
 * Take the block out that was freed last.
 *
 * @param struct allocator_pool *pool
 *   The pool, which has a freed block.
 *
 * @return void*
 *   The block. It held the address of the one that was freed before it.
 */
static void* pool_take_freed_block(struct allocator_pool *pool) {
  void *freed_block = pool->free_block;
  memcpy(&pool->free_block, freed_block, sizeof(pool->free_block));
  return freed_block;
}

/**
 * Take the next block that was never given.
 *
 * @param struct allocator_pool *pool
 *   The pool.
 *
 * @return void*
 *   The block, or NULL when each one was given before.
 */
static void* pool_take_new_block(struct allocator_pool *pool) {
  if (pool->given_count == pool->block_count) {
    return NULL;
  }
  unsigned char *new_block = pool->memory + pool->given_count * pool->block_size;
  pool->given_count++;
  return new_block;
}

/**
 * Allocate a block.
 *
 * @param size_t size
 *   The size in bytes.
 * @param void *context
 *   The pool.
 *
 * @return void*
 *   The block, or NULL when no block is free.
 */
static void* allocate_in_pool(size_t size, void *context) {
  struct allocator_pool *pool = context;
  if (size > pool->largest_request) {
    return pool_ask_larger(pool, size);
  }

  // A freed one comes first. So a new one is only taken when all others are in
  // use, and the number of those that were ever given is the peak.
  if (pool->free_block != NULL) {
    return pool_take_freed_block(pool);
  }
  return pool_take_new_block(pool);
}

/**
 * Free a block.
 *
 * @param void *block
 *   The block.
 * @param void *context
 *   The pool.
 */
static void free_in_pool(void *block, void *context) {
  struct allocator_pool *pool = context;
  if (!pool_is_own_block(pool, block)) {
    pool_free_in_larger(pool, block);
    return;
  }
  memcpy(block, &pool->free_block, sizeof(pool->free_block));
  pool->free_block = block;
}

/**
 * Give a block another size: where it is, when it is large enough, or in the larger
 * allocator.
 *
 * @param void *block
 *   The block.
 * @param size_t size
 *   The new size in bytes.
 * @param void *context
 *   The pool.
 *
 * @return void*
 *   The block, or NULL when there is no larger one, and then the old one is as it
 *   was.
 */
static void* resize_in_pool(void *block, size_t size, void *context) {
  struct allocator_pool *pool = context;
  if (!pool_is_own_block(pool, block)) {
    return pool_resize_in_larger(pool, block, size);
  }
  if (size <= pool->largest_request) {
    return block;
  }
  void *larger_block = pool_ask_larger(pool, size);
  if (larger_block == NULL) {
    return NULL;
  }

  // The pool doesn't know how many bytes were asked for, so it copies all.
  memcpy(larger_block, block, pool->largest_request);
  free_in_pool(block, pool);
  return larger_block;
}

/**
 * Give the size of a block in units of the alignment. In bytes, a very large size that is
 * rounded up could wrap around to 0.
 *
 * @param size_t size
 *   The size that the program wants, in bytes; not 0.
 *
 * @return size_t
 *   The number of units. The block has room for an address, which it holds while it is
 *   free.
 */
static size_t pool_block_units(size_t size) {
  size_t needed_size = (size < sizeof(void *)) ? sizeof(void *) : size;
  return num_divide_up(needed_size, ALLOCATOR_ALIGNMENT);
}

/**
 * Give how many blocks an array has room for.
 *
 * @param const void *memory
 *   The array.
 * @param size_t size
 *   Its size in bytes.
 * @param size_t block_units
 *   The size of a block in units of the alignment.
 *
 * @return size_t
 *   The number of blocks; the first one starts at the first address that is aligned.
 */
static size_t pool_count_blocks(const void *memory, size_t size, size_t block_units) {
  size_t skipped_size = allocator_internal_skipped_size(memory);
  if (size < skipped_size) {
    return 0;
  }
  size_t units = (size - skipped_size) / ALLOCATOR_ALIGNMENT;
  return units / block_units;
}

/** {@inheritdoc} */
int allocator_pool_start(struct allocator_pool *pool, void *memory, size_t size, size_t block_size) {
  if (pool == NULL || memory == NULL || block_size == 0) {
    return 1;
  }
  size_t block_units = pool_block_units(block_size);
  size_t block_count = pool_count_blocks(memory, size, block_units);
  if (block_count == 0) {
    return 1;
  }
  unsigned char *bytes = memory;
  pool->memory = bytes + allocator_internal_skipped_size(memory);
  pool->largest_request = block_size;
  pool->block_size = block_units * ALLOCATOR_ALIGNMENT;
  pool->block_count = block_count;
  pool->given_count = 0;
  pool->free_block = NULL;
  pool->larger = allocator_internal_without_functions();
  return 0;
}

/**
 * Tell whether a pool stands in a row of pools: the first allocator, the larger one of
 * that, and so on.
 *
 * The row always has an end. A circle would need a pool that hands its requests back to
 * an earlier one, and allocator_pool_set_larger() refuses that.
 *
 * @param const struct allocator_pool *pool
 *   The pool.
 * @param const struct allocator *first
 *   The first allocator of the row. An allocator that is no pool ends it.
 *
 * @return int
 *   1 when it does; otherwise 0.
 */
static int pool_stands_in_row(const struct allocator_pool *pool, const struct allocator *first) {
  const struct allocator *next = first;
  while (next->allocate == allocate_in_pool) {
    const struct allocator_pool *next_pool = next->context;
    if (next_pool == pool) {
      return 1;
    }
    next = &next_pool->larger;
  }
  return 0;
}

/**
 * Tell whether a pool can hand its larger requests to an allocator from now on.
 *
 * @param const struct allocator_pool *pool
 *   The pool, or NULL.
 * @param const struct allocator *larger
 *   The allocator, or NULL.
 *
 * @return int
 *   1 when it can; otherwise 0.
 */
static int pool_larger_is_allowed(const struct allocator_pool *pool, const struct allocator *larger) {
  if (pool == NULL || pool->larger.allocate != NULL || pool->given_count > 0) {
    return 0;
  }
  return allocator_internal_is_complete(larger) && !pool_stands_in_row(pool, larger);
}

/** {@inheritdoc} */
int allocator_pool_set_larger(struct allocator_pool *pool, const struct allocator *larger) {
  if (!pool_larger_is_allowed(pool, larger)) {
    return 1;
  }
  pool->larger = *larger;
  return 0;
}

/** {@inheritdoc} */
struct allocator allocator_pool_functions(struct allocator_pool *pool) {
  if (pool == NULL) {
    return allocator_internal_without_functions();
  }
  struct allocator functions = {.allocate = allocate_in_pool, .resize = resize_in_pool, .release = free_in_pool, .context = pool};
  return functions;
}

/** {@inheritdoc} */
size_t allocator_pool_capacity(const struct allocator_pool *pool) {
  if (pool == NULL) {
    return SIZE_MAX;
  }
  return pool->block_count;
}

/** {@inheritdoc} */
size_t allocator_pool_needed_blocks(const struct allocator_pool *pool) {
  if (pool == NULL) {
    return SIZE_MAX;
  }
  return pool->given_count;
}
