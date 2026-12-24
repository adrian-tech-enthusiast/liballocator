#include <stdint.h>
#include <string.h>
#include "../include/allocator_pool.h"
#include "complete_allocator.h"

/**
 * Every block starts at a multiple of this.
 */
#define POOL_ALIGNMENT _Alignof(max_align_t)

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
static int is_own_block(const struct allocator_pool *pool, const void *block) {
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
static void *ask_larger(const struct allocator_pool *pool, size_t size) {
  if (pool->larger.allocate == NULL) {
    return NULL;
  }
  return pool->larger.allocate(size, pool->larger.context);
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
static void *allocate_in_pool(size_t size, void *context) {
  struct allocator_pool *pool = context;
  if (size > pool->largest_request) {
    return ask_larger(pool, size);
  }

  // A freed one comes first. So a new one is only taken when all others are in
  // use, and the number of those that were ever given is the peak.
  if (pool->free_block != NULL) {
    void *freed_block = pool->free_block;
    memcpy(&pool->free_block, freed_block, sizeof(pool->free_block));
    return freed_block;
  }
  if (pool->given_count == pool->block_count) {
    return NULL;
  }
  unsigned char *new_block = pool->memory + pool->given_count * pool->block_size;
  pool->given_count++;
  return new_block;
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
  if (!is_own_block(pool, block)) {
    pool->larger.release(block, pool->larger.context);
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
static void *resize_in_pool(void *block, size_t size, void *context) {
  struct allocator_pool *pool = context;
  if (!is_own_block(pool, block)) {
    return pool->larger.resize(block, size, pool->larger.context);
  }
  if (size <= pool->largest_request) {
    return block;
  }
  void *larger_block = ask_larger(pool, size);
  if (larger_block == NULL) {
    return NULL;
  }

  // The pool doesn't know how many bytes were asked for, so it copies all.
  memcpy(larger_block, block, pool->largest_request);
  free_in_pool(block, pool);
  return larger_block;
}

/** {@inheritdoc} */
int allocator_pool_start(struct allocator_pool *pool, void *memory, size_t size, size_t block_size, const struct allocator *larger) {
  if (pool == NULL || memory == NULL || block_size == 0) {
    return 1;
  }
  if (larger != NULL && !allocator_is_complete(larger)) {
    return 1;
  }

  // The first block starts at the first address that is aligned.
  size_t unaligned_size = (uintptr_t)memory % POOL_ALIGNMENT;
  size_t skipped_size = (POOL_ALIGNMENT - unaligned_size) % POOL_ALIGNMENT;
  if (size < skipped_size) {
    return 1;
  }

  // A free block holds an address. The sizes are counted in units of the alignment,
  // because the bytes of a very large block, rounded up, could wrap around to 0.
  size_t needed_size = block_size;
  if (needed_size < sizeof(pool->free_block)) {
    needed_size = sizeof(pool->free_block);
  }
  size_t block_units = (needed_size - 1) / POOL_ALIGNMENT + 1;
  size_t block_count = (size - skipped_size) / POOL_ALIGNMENT / block_units;
  if (block_count == 0) {
    return 1;
  }
  unsigned char *bytes = memory;
  pool->memory = bytes + skipped_size;
  pool->largest_request = block_size;
  pool->block_size = block_units * POOL_ALIGNMENT;
  pool->block_count = block_count;
  pool->given_count = 0;
  pool->free_block = NULL;
  pool->larger = (struct allocator){NULL, NULL, NULL, NULL};
  if (larger != NULL) {
    pool->larger = *larger;
  }
  return 0;
}

/** {@inheritdoc} */
struct allocator allocator_pool_functions(struct allocator_pool *pool) {
  struct allocator functions = {allocate_in_pool, resize_in_pool, free_in_pool, pool};
  return functions;
}

/** {@inheritdoc} */
size_t allocator_pool_blocks(const struct allocator_pool *pool) {
  return pool->block_count;
}

/** {@inheritdoc} */
size_t allocator_pool_peak(const struct allocator_pool *pool) {
  return pool->given_count;
}
