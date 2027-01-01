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
 * @file arena.c
 * @brief The arena and the pool where the alignment is 8 bytes.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <test.h>
#include "../../../include/allocator.h"
#include "../../../include/allocator_arena.h"
#include "../../../include/allocator_pool.h"
#include "../../../tests/arena_calls.h"
#include "../../../tests/chosen_allocator.h"
#include "../../../tests/pool_calls.h"

/**
 * Here the alignment is smaller than the 16 bytes of a piece's own fields.
 */
_Static_assert(sizeof(size_t) == 8 && _Alignof(max_align_t) == 8, "compile this with -mlong-double-64");

/**
 * The largest array for two blocks, and the largest block in it.
 */
#define LARGEST_ARRAY 160
#define LARGEST_BLOCK 48

/**
 * Start an arena in the smallest array, and in one that is a byte smaller: 16
 * bytes stand before the block, and 16 are for it. In an array that starts one
 * byte late, 7 are lost.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_smallest_array(void) {
  _Alignas(16) unsigned char memory[48];
  struct allocator_arena arena;
  enum allocator_status status = allocator_arena_start(&arena, memory, 32);
  enum allocator_status late_status = allocator_arena_start(&arena, memory + 1, 39);
  enum allocator_status small_status = allocator_arena_start(&arena, memory, 31);
  enum allocator_status late_small_status = allocator_arena_start(&arena, memory + 1, 38);
  bool is_started = status == ALLOCATOR_OK && late_status == ALLOCATOR_OK;
  bool is_refused = small_status == ALLOCATOR_BAD_ARGUMENT && late_small_status == ALLOCATOR_BAD_ARGUMENT;
  size_t failure_count = unit_test_report("an alignment of 8", "the smallest array", is_started);
  failure_count += unit_test_report("an alignment of 8", "one byte less", is_refused);
  return failure_count;
}

/**
 * Put two blocks into an arena, one after the other, and fill both.
 *
 * @param unsigned char *memory
 *   The array.
 * @param size_t size
 *   Its size in bytes.
 * @param size_t first_size
 *   The size of the first block.
 * @param size_t second_size
 *   The size of the second one.
 *
 * @return size_t
 *   0 when each block is aligned and keeps its bytes, or when there is no room;
 *   otherwise 1.
 */
static size_t fill_two_blocks(unsigned char *memory, size_t size, size_t first_size, size_t second_size) {
  struct allocator_arena arena;
  enum allocator_status status = allocator_arena_start(&arena, memory, size);
  if (status != ALLOCATOR_OK) {
    return 0;
  }
  struct allocator functions = allocator_arena_functions(&arena);
  unsigned char *first = functions.allocate(first_size, functions.context);
  unsigned char *second = functions.allocate(second_size, functions.context);
  if (first == NULL || second == NULL) {
    return 0;
  }
  memset(first, 'a', first_size);
  memset(second, 'b', second_size);
  bool is_aligned = (uintptr_t)first % 8 == 0 && (uintptr_t)second % 8 == 0;
  bool is_kept = first[0] == 'a' && first[first_size - 1] == 'a';
  return (is_aligned && is_kept) ? 0 : 1;
}

/**
 * Put two blocks of every size into an array.
 *
 * @param unsigned char *memory
 *   The array.
 * @param size_t size
 *   Its size in bytes.
 *
 * @return size_t
 *   How many pairs were wrong.
 */
static size_t fill_every_pair(unsigned char *memory, size_t size) {
  size_t wrong_count = 0;
  for (size_t pair = 0; pair < LARGEST_BLOCK * LARGEST_BLOCK; pair++) {
    size_t first_size = pair % LARGEST_BLOCK + 1;
    size_t second_size = pair / LARGEST_BLOCK + 1;
    wrong_count += fill_two_blocks(memory, size, first_size, second_size);
  }
  return wrong_count;
}

/**
 * Put two blocks of every size into arrays of every size, at each of 16
 * addresses. Each array ends where its block of malloc() ends, so that
 * AddressSanitizer sees a write behind it.
 *
 * @return size_t
 *   0 when the test passed; otherwise 1.
 */
static size_t test_every_size(void) {
  size_t wrong_count = 0;
  for (size_t place = 0; place < 16 * LARGEST_ARRAY; place++) {
    size_t offset = place % 16;
    size_t size = place / 16 + 1;
    unsigned char *memory = malloc(offset + size);
    if (memory == NULL) {
      return unit_test_report("an alignment of 8", "an array of every size", false);
    }
    wrong_count += fill_every_pair(memory + offset, size);
    free(memory);
  }
  return unit_test_report("an alignment of 8", "two blocks of every size, in arrays of every size", wrong_count == 0);
}

/**
 * Make random calls in arenas that are as small as they can be.
 *
 * @return size_t
 *   0 when the test passed; otherwise 1.
 */
static size_t test_random_calls(void) {
  size_t wrong_count = run_arena_calls();
  return unit_test_report("an alignment of 8", "random calls, in arrays that are just large enough", wrong_count == 0);
}

/**
 * Start a pool with blocks of 8 bytes, the smallest there are: a free one holds an
 * address. Then let three pools behind each other answer many calls.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_pools(void) {
  _Alignas(16) unsigned char memory[32];
  struct allocator_pool pool;
  enum allocator_status status = allocator_pool_start(&pool, 1, memory + 1, 31);
  if (status != ALLOCATOR_OK) {
    return unit_test_report("an alignment of 8", "a pool in an array of 31 bytes", false);
  }
  struct allocator functions = allocator_pool_functions(&pool);
  void *first = functions.allocate(1, functions.context);
  void *second = functions.allocate(1, functions.context);
  size_t block_count = allocator_pool_capacity(&pool);
  bool is_in_a_row = first == memory + 8 && second == memory + 16 && block_count == 3;
  size_t failure_count = unit_test_report("an alignment of 8", "three blocks of 8 bytes, in an array that starts late", is_in_a_row);
  size_t wrong_count = run_pool_calls(8, 200000);
  failure_count += unit_test_report("an alignment of 8", "random calls in three pools", wrong_count == 0);
  return failure_count;
}

/**
 * Run the arena on a machine that aligns to 8 bytes.
 *
 * @return int
 *   EXIT_SUCCESS, or EXIT_FAILURE when a test failed.
 */
int main(void) {
  // The random calls go to the arena through this one.
  const struct allocator *chosen = chosen_allocator();
  enum allocator_status status = allocator_set(chosen);
  if (status != ALLOCATOR_OK) {
    return EXIT_FAILURE;
  }
  size_t failure_count = test_smallest_array();
  failure_count += test_every_size();
  failure_count += test_random_calls();
  failure_count += test_pools();
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
