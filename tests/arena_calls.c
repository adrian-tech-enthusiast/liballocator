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
 * @file arena_calls.c
 * @brief Random calls in arenas that are just as large as they need.
 */

#include <stddef.h>
#include <stdint.h>
#include "../include/allocator.h"
#include "../include/allocator_arena.h"
#include "arena_calls.h"
#include "chosen_allocator.h"
#include "random_calls.h"

/**
 * The size of the arena that has room for every random call.
 */
#define LARGE_SIZE 100000

/**
 * How many random calls one run makes, and how large their blocks are at most.
 */
#define RANDOM_CALL_COUNT 500
#define LARGEST_RANDOM_SIZE 1000

/**
 * How many runs of random calls there are, each with a seed of its own.
 */
#define RANDOM_RUN_COUNT 10

/**
 * Make random calls in an arena.
 *
 * @param unsigned char *memory
 *   Its array.
 * @param size_t size
 *   The size of the array in bytes.
 * @param uint64_t seed
 *   The seed of the calls.
 * @param size_t *needed_size_out
 *   Receives the size that these calls need.
 *
 * @return size_t
 *   The number of bytes that were wrong, and of blocks that weren't there.
 */
static size_t run_calls_in_arena(unsigned char *memory, size_t size, uint64_t seed, size_t *needed_size_out) {
  struct allocator_arena arena;
  enum allocator_status status = allocator_arena_start(&arena, memory, size);
  if (status != ALLOCATOR_OK) {
    return 1;
  }
  struct allocator functions = allocator_arena_functions(&arena);
  choose_allocator(&functions);
  size_t wrong_count = run_random_calls(seed, RANDOM_CALL_COUNT, LARGEST_RANDOM_SIZE);
  choose_allocator(NULL);
  *needed_size_out = allocator_arena_needed_size(&arena);
  return wrong_count;
}

/**
 * Make random calls in an arena of exactly the size that they need, at each of 16
 * addresses.
 *
 * @param size_t needed_size
 *   The size that the arena named for these calls.
 * @param uint64_t seed
 *   Their seed.
 *
 * @return size_t
 *   The number of bytes that were wrong, and of blocks that weren't there.
 */
static size_t run_calls_in_needed_size(size_t needed_size, uint64_t seed) {
  size_t wrong_count = 0;
  for (size_t offset = 0; offset < 16; offset++) {
    unsigned char *memory = allocator_allocate(needed_size + offset, 1);
    if (memory == NULL) {
      return wrong_count + 1;
    }
    size_t same_size = 0;
    wrong_count += run_calls_in_arena(memory + offset, needed_size, seed, &same_size);
    allocator_free(memory);
  }
  return wrong_count;
}

/** {@inheritdoc} */
size_t run_arena_calls(void) {
  static unsigned char memory[LARGE_SIZE];
  size_t wrong_count = 0;
  for (uint64_t seed = 1; seed <= RANDOM_RUN_COUNT; seed++) {
    size_t needed_size = 0;
    wrong_count += run_calls_in_arena(memory, sizeof(memory), seed, &needed_size);
    wrong_count += run_calls_in_needed_size(needed_size, seed);
  }
  return wrong_count;
}
