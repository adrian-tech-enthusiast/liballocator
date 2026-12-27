#include <stddef.h>
#include <string.h>
#include <prng.h>
#include "../include/allocator_pool.h"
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
 * What the test knows about the pools without asking them.
 */
struct pool_books {

  /**
   * The arrays of the pools.
   *
   * @var _Alignas(max_align_t) unsigned char memory[POOL_COUNT][BLOCK_COUNT * LARGEST_BLOCK].
   */
  _Alignas(max_align_t) unsigned char memory[POOL_COUNT][BLOCK_COUNT * LARGEST_BLOCK];

  /**
   * 1 for each block that somebody owns; otherwise 0.
   *
   * @var int is_owned[POOL_COUNT][BLOCK_COUNT].
   */
  int is_owned[POOL_COUNT][BLOCK_COUNT];

  /**
   * How many blocks of each pool are owned.
   *
   * @var size_t owned_count[POOL_COUNT].
   */
  size_t owned_count[POOL_COUNT];

  /**
   * The most that were owned at the same time.
   *
   * @var size_t peak[POOL_COUNT].
   */
  size_t peak[POOL_COUNT];
};

/**
 * Someone who has a block, or none.
 */
struct owner {

  /**
   * The block, or NULL.
   *
   * @var unsigned char *bytes.
   */
  unsigned char *bytes;

  /**
   * The size that was asked for, in bytes.
   *
   * @var size_t size.
   */
  size_t size;

  /**
   * What each byte holds.
   *
   * @var unsigned char mark.
   */
  unsigned char mark;
};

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
 * Find the pool that a block is from.
 *
 * @param const struct pool_books *books
 *   The books.
 * @param const unsigned char *bytes
 *   The block.
 * @param size_t *block_index_out
 *   Where its number in the pool goes.
 *
 * @return size_t
 *   The pool; POOL_COUNT when no block of a pool starts there.
 */
static size_t find_block(const struct pool_books *books, const unsigned char *bytes, size_t *block_index_out) {
  for (size_t pool_index = 0; pool_index < POOL_COUNT; pool_index++) {
    for (size_t i = 0; i < BLOCK_COUNT; i++) {
      if (books->memory[pool_index] + i * block_sizes[pool_index] == bytes) {
        *block_index_out = i;
        return pool_index;
      }
    }
  }
  return POOL_COUNT;
}

/**
 * Write a new block into the books.
 *
 * @param struct pool_books *books
 *   The books.
 * @param const unsigned char *bytes
 *   The block, or NULL.
 * @param size_t size
 *   What was asked for.
 *
 * @return size_t
 *   0 when it is the right answer: a block that nobody owns, from the pool that fits, or
 *   NULL when that one is empty. Otherwise 1.
 */
static size_t enter_block(struct pool_books *books, const unsigned char *bytes, size_t size) {
  size_t expected_pool = find_pool(size);
  int has_block = expected_pool < POOL_COUNT && books->owned_count[expected_pool] < BLOCK_COUNT;
  if (bytes == NULL || has_block == 0) {
    return (bytes != NULL) || has_block;
  }
  size_t block_index = 0;
  size_t pool_index = find_block(books, bytes, &block_index);
  if (pool_index != expected_pool || books->is_owned[pool_index][block_index] != 0) {
    return 1;
  }
  books->is_owned[pool_index][block_index] = 1;
  books->owned_count[pool_index]++;
  if (books->owned_count[pool_index] > books->peak[pool_index]) {
    books->peak[pool_index] = books->owned_count[pool_index];
  }
  return 0;
}

/**
 * Take a block that was freed out of the books.
 *
 * @param struct pool_books *books
 *   The books.
 * @param const unsigned char *bytes
 *   The block, which is in them.
 */
static void remove_block(struct pool_books *books, const unsigned char *bytes) {
  size_t block_index = 0;
  size_t pool_index = find_block(books, bytes, &block_index);
  if (pool_index < POOL_COUNT) {
    books->is_owned[pool_index][block_index] = 0;
    books->owned_count[pool_index]--;
  }
}

/**
 * Count the bytes of an owner's block that are not what they have to be.
 *
 * @param const struct owner *owner
 *   The owner.
 *
 * @return size_t
 *   The number of wrong bytes.
 */
static size_t count_wrong_bytes(const struct owner *owner) {
  size_t wrong_count = 0;
  for (size_t i = 0; i < owner->size; i++) {
    if (owner->bytes[i] != owner->mark) {
      wrong_count++;
    }
  }
  return wrong_count;
}

/**
 * Let an owner without a block ask for one.
 *
 * @param const struct allocator *pools
 *   The pools.
 * @param struct pool_books *books
 *   The books.
 * @param struct owner *owner
 *   The owner, whose mark is set.
 * @param size_t size
 *   The size in bytes.
 *
 * @return size_t
 *   The number of wrong answers.
 */
static size_t allocate_block(const struct allocator *pools, struct pool_books *books, struct owner *owner, size_t size) {
  owner->bytes = pools->allocate(size, pools->context);
  size_t wrong_count = enter_block(books, owner->bytes, size);
  if (owner->bytes != NULL) {
    owner->size = size;
    memset(owner->bytes, owner->mark, size);
  }
  return wrong_count;
}

/**
 * Let an owner ask for another size. The block stays when it is large enough, and
 * otherwise it moves with its bytes, or stays when no larger one is free.
 *
 * @param const struct allocator *pools
 *   The pools.
 * @param struct pool_books *books
 *   The books.
 * @param struct owner *owner
 *   The owner, who has a block.
 * @param size_t size
 *   The new size in bytes.
 *
 * @return size_t
 *   The number of wrong answers and bytes.
 */
static size_t resize_block(const struct allocator *pools, struct pool_books *books, struct owner *owner, size_t size) {
  size_t block_index = 0;
  size_t pool_index = find_block(books, owner->bytes, &block_index);
  unsigned char *old_bytes = owner->bytes;
  unsigned char *new_bytes = pools->resize(old_bytes, size, pools->context);
  if (pool_index < POOL_COUNT && size <= block_sizes[pool_index]) {
    if (new_bytes != old_bytes) {
      return 1;
    }
    if (size < owner->size) {
      owner->size = size;
    }
    size_t wrong_count = count_wrong_bytes(owner);
    owner->size = size;
    memset(owner->bytes, owner->mark, size);
    return wrong_count;
  }

  // The new block is entered first: until then, the old one was in use too.
  size_t wrong_count = enter_block(books, new_bytes, size);
  if (new_bytes == NULL) {
    return wrong_count + count_wrong_bytes(owner);
  }
  remove_block(books, old_bytes);
  owner->bytes = new_bytes;
  wrong_count += count_wrong_bytes(owner);
  owner->size = size;
  memset(owner->bytes, owner->mark, size);
  return wrong_count;
}

/**
 * Let an owner free the block.
 *
 * @param const struct allocator *pools
 *   The pools.
 * @param struct pool_books *books
 *   The books.
 * @param struct owner *owner
 *   The owner, who has a block.
 *
 * @return size_t
 *   The number of wrong bytes in it.
 */
static size_t free_block(const struct allocator *pools, struct pool_books *books, struct owner *owner) {
  size_t wrong_count = count_wrong_bytes(owner);
  remove_block(books, owner->bytes);
  pools->release(owner->bytes, pools->context);
  owner->bytes = NULL;
  owner->size = 0;
  return wrong_count;
}

/**
 * Compare the peaks, and take every block of every pool at the end. Each pool has to
 * have been empty once, or the calls have shown too little.
 *
 * @param const struct allocator *pools
 *   The pools, with every block free.
 * @param const struct allocator_pool *pool_list
 *   Each of them.
 * @param struct pool_books *books
 *   The books.
 *
 * @return size_t
 *   The number of wrong answers.
 */
static size_t check_end(const struct allocator *pools, const struct allocator_pool *pool_list, struct pool_books *books) {
  size_t wrong_count = 0;
  for (size_t pool_index = 0; pool_index < POOL_COUNT; pool_index++) {
    size_t peak = allocator_pool_needed_blocks(&pool_list[pool_index]);
    size_t block_count = allocator_pool_capacity(&pool_list[pool_index]);
    if (peak != BLOCK_COUNT || peak != books->peak[pool_index] || block_count != BLOCK_COUNT) {
      wrong_count++;
    }

    // One request more than there are blocks: the last one gets nothing.
    for (size_t i = 0; i <= BLOCK_COUNT; i++) {
      unsigned char *bytes = pools->allocate(block_sizes[pool_index], pools->context);
      wrong_count += enter_block(books, bytes, block_sizes[pool_index]);
    }
  }
  return wrong_count;
}

/** {@inheritdoc} */
size_t run_pool_calls(uint64_t seed, int step_count) {
  struct pool_books books;
  memset(&books, 0, sizeof(books));
  struct allocator_pool pool_list[POOL_COUNT];
  size_t wrong_count = 0;

  // From the largest blocks to the smallest: each pool has to know the next one.
  struct allocator pools;
  for (size_t i = POOL_COUNT; i > 0; i--) {
    size_t memory_size = BLOCK_COUNT * block_sizes[i - 1];
    wrong_count += (size_t)allocator_pool_start(&pool_list[i - 1], books.memory[i - 1], memory_size, block_sizes[i - 1]);
    if (i < POOL_COUNT) {
      wrong_count += (size_t)allocator_pool_set_larger(&pool_list[i - 1], &pools);
    }
    pools = allocator_pool_functions(&pool_list[i - 1]);
  }

  struct owner owners[OWNER_COUNT] = {{NULL, 0, 0}};
  struct prng prng;
  prng_seed(&prng, seed);
  for (int step = 0; step < step_count; step++) {
    struct owner *owner = &owners[prng_next_below(&prng, OWNER_COUNT)];
    size_t limit_index = (size_t)prng_next_below(&prng, POOL_COUNT + 1);
    size_t size = (size_t)prng_next_below(&prng, request_limits[limit_index]) + 1;
    if (owner->bytes == NULL) {
      owner->mark = (unsigned char)prng_next_below(&prng, 256);
      wrong_count += allocate_block(&pools, &books, owner, size);
    } else if (prng_next_below(&prng, 2) == 0) {
      wrong_count += resize_block(&pools, &books, owner, size);
    } else {
      wrong_count += free_block(&pools, &books, owner);
    }
  }
  for (size_t i = 0; i < OWNER_COUNT; i++) {
    if (owners[i].bytes != NULL) {
      wrong_count += free_block(&pools, &books, &owners[i]);
    }
  }
  return wrong_count + check_end(&pools, pool_list, &books);
}
