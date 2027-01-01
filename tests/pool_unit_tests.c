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
 * @file pool_unit_tests.c
 * @brief Test which blocks a pool gives, what it refuses, and what it hands on to a larger
 *   allocator.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <test.h>
#include "../include/allocator.h"
#include "../include/allocator_pool.h"
#include "../include/allocator_strict.h"
#include "block_steps.h"
#include "chosen_allocator.h"
#include "pool_calls.h"
#include "pool_unit_tests.h"

/**
 * The room for the name of a check.
 */
#define NAME_SIZE 128

/**
 * The numbers of these tests are the ones of a 64-bit PC: each block starts at a
 * multiple of 16.
 */
_Static_assert(sizeof(void *) == 8 && _Alignof(max_align_t) == 16, "these tests need a 64-bit PC");

/**
 * The test with two pools has two blocks of 16 bytes, and two of 64.
 */
#define SMALL_POOL_SIZE 32
#define LARGE_POOL_SIZE 128

/**
 * An array, a size of the blocks, and whether a pool starts with them.
 */
struct start_case {

  /**
   * What is special about them.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * How far behind a multiple of 16 the array starts.
   *
   * @var size_t offset.
   */
  size_t offset;

  /**
   * The size of the array in bytes.
   *
   * @var size_t size.
   */
  size_t size;

  /**
   * The largest request that the pool has to give.
   *
   * @var size_t block_size.
   */
  size_t block_size;

  /**
   * The number of blocks; 0 when no pool can start.
   *
   * @var size_t expected_count.
   */
  size_t expected_count;
};

/**
 * The arrays.
 */
static const struct start_case start_cases[] = {
  {"one block of 16 bytes", 0, 16, 16, 1},
  {"one byte less than a block", 0, 15, 16, 0},
  {"three blocks and a rest", 0, 63, 16, 3},
  {"a block of 1 byte takes 16", 0, 48, 1, 3},
  {"a block of 17 bytes takes 32", 0, 95, 17, 2},
  {"a block as large as the array", 0, 64, 64, 1},
  {"a block larger than the array", 0, 64, 65, 0},
  {"a block of SIZE_MAX bytes", 0, 64, SIZE_MAX, 0},
  {"a block of no size", 0, 64, 0, 0},
  {"an array that starts 1 byte late", 1, 31, 16, 1},
  {"one byte less than that", 1, 30, 16, 0},
  {"an array that starts 15 bytes late", 15, 17, 16, 1},
  {"an array that ends before the first multiple of 16", 1, 14, 16, 0},
  {"an array of no size", 0, 0, 16, 0},
};

/**
 * A step, and how many blocks of the pool it takes at most until then.
 */
struct pool_step {

  /**
   * The step. ELSEWHERE is a block of malloc().
   *
   * @var struct block_step step.
   */
  struct block_step step;

  /**
   * What allocator_pool_needed_blocks() has to give after it.
   *
   * @var size_t needed_blocks.
   */
  size_t needed_blocks;
};

/**
 * An array, the size of its blocks, and what a pool in it has to answer.
 */
struct pool_script {

  /**
   * What the steps show, for the lines of the test.
   *
   * @var const char *subject.
   */
  const char *subject;

  /**
   * How far behind a multiple of 16 the array starts.
   *
   * @var size_t offset.
   */
  size_t offset;

  /**
   * The size of the array in bytes.
   *
   * @var size_t size.
   */
  size_t size;

  /**
   * The largest request that the pool has to give.
   *
   * @var size_t block_size.
   */
  size_t block_size;

  /**
   * True when malloc() stands behind the pool.
   *
   * @var bool has_larger.
   */
  bool has_larger;

  /**
   * The steps. Their places count from the start of the array.
   *
   * @var const struct pool_step *steps.
   */
  const struct pool_step *steps;

  /**
   * The number of steps.
   *
   * @var size_t step_count.
   */
  size_t step_count;
};

/**
 * Take every block of a pool, and take them again after they were freed. The array starts
 * one byte late, so the first block starts 15 bytes behind it, and each takes 32 bytes.
 */
static const struct pool_step block_steps[] = {
  {{"the first block", ALLOCATE, 0, 24, 15}, 1},
  {{"the second one stands behind it", ALLOCATE, 1, 1, 47}, 2},
  {{"a third one doesn't fit", ALLOCATE, 2, 24, REFUSED}, 2},
  {{"the first one is freed", FREE, 0, 0, 0}, 2},
  {{"the second one is freed after it", FREE, 1, 0, 0}, 2},
  {{"the block that was freed last comes first", ALLOCATE, 0, 24, 47}, 2},
  {{"then comes the other one", ALLOCATE, 1, 24, 15}, 2},
  {{"it is empty again after both", ALLOCATE, 2, 24, REFUSED}, 2},
};

/**
 * Free a block and take it again, while there are others that were never given.
 */
static const struct pool_step reuse_steps[] = {
  {{"the first block", ALLOCATE, 0, 16, 0}, 1},
  {{"it is freed", FREE, 0, 0, 0}, 1},
  {{"it comes before a new one", ALLOCATE, 0, 16, 0}, 1},
};

/**
 * Let the only block of a pool move to malloc(). AddressSanitizer sees when more is
 * copied than the block has: there is nothing behind it.
 */
static const struct pool_step last_block_steps[] = {
  {{"it has the whole array", ALLOCATE, 0, 16, 0}, 1},
  {{"it moves to malloc() with its bytes", RESIZE, 0, 1000, ELSEWHERE}, 1},
  {{"it goes back to malloc()", FREE, 0, 0, 0}, 1},
};

/**
 * Let a block of 20 bytes move to one of 21. Its place in the pool has 32, so
 * AddressSanitizer sees when more is copied than the 20 that were asked for.
 */
static const struct pool_step smaller_request_steps[] = {
  {{"it has a place of 32", ALLOCATE, 0, 20, 0}, 1},
  {{"it moves to one of 21 with its bytes", RESIZE, 0, 21, ELSEWHERE}, 1},
  {{"it goes back to malloc()", FREE, 0, 0, 0}, 1},
};

/**
 * Ask for sizes around the largest one, without a larger allocator.
 */
static const struct pool_step size_steps[] = {
  {{"one byte more than a block has is refused", ALLOCATE, 0, 21, REFUSED}, 0},
  {{"exactly as much isn't", ALLOCATE, 0, 20, 0}, 1},
  {{"a block stays when it shrinks", RESIZE, 0, 1, 0}, 1},
  {{"it stays when it grows to the largest size", RESIZE, 0, 20, 0}, 1},
  {{"one byte more is refused", RESIZE, 0, 21, REFUSED}, 1},
  {{"the block is as it was after all that", FREE, 0, 0, 0}, 1},
};

/**
 * Every script.
 */
static const struct pool_script scripts[] = {
  {"the pool", 1, 96, 24, false, block_steps, sizeof(block_steps) / sizeof(block_steps[0])},
  {"a block that is used again", 0, 48, 16, false, reuse_steps, sizeof(reuse_steps) / sizeof(reuse_steps[0])},
  {"the last block", 0, 16, 16, true, last_block_steps, sizeof(last_block_steps) / sizeof(last_block_steps[0])},
  {"a block of 20 bytes", 0, 32, 20, true, smaller_request_steps, sizeof(smaller_request_steps) / sizeof(smaller_request_steps[0])},
  {"a size for a pool", 0, 64, 20, false, size_steps, sizeof(size_steps) / sizeof(size_steps[0])},
};

/**
 * Where two pools stand in one array.
 */
struct pool_order {

  /**
   * What to call it.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * Where the pool with the small blocks starts.
   *
   * @var size_t small_start.
   */
  size_t small_start;

  /**
   * Where the pool with the large blocks starts.
   *
   * @var size_t large_start.
   */
  size_t large_start;
};

/**
 * Both orders. The pools touch each other, so an address at the border has to be told
 * apart.
 */
static const struct pool_order pool_orders[] = {
  {"a pool before the larger one", 0, SMALL_POOL_SIZE},
  {"a pool behind the larger one", LARGE_POOL_SIZE, 0},
};

/**
 * A step in two pools.
 */
struct two_pool_step {

  /**
   * The step. Its place counts from the start of the pool.
   *
   * @var struct block_step step.
   */
  struct block_step step;

  /**
   * True when the block has to be a large one.
   *
   * @var bool is_large.
   */
  bool is_large;
};

/**
 * Move a block from the small ones to the large ones, and use both pools up.
 */
static const struct two_pool_step two_pool_steps[] = {
  {{"a small block", ALLOCATE, 0, 16, 0}, false},
  {{"the last small block", ALLOCATE, 1, 16, 16}, false},
  {{"a small request doesn't take a large block", ALLOCATE, 2, 1, REFUSED}, false},
  {{"a block that grows moves with its bytes", RESIZE, 0, 17, 0}, true},
  {{"it stays there when it shrinks", RESIZE, 0, 1, 0}, true},
  {{"its old place is free", ALLOCATE, 2, 16, 0}, false},
  {{"the last large block", ALLOCATE, 3, 64, 64}, true},
  {{"without a large block, a small one can't grow", RESIZE, 2, 64, REFUSED}, false},
  {{"a small block is freed", FREE, 1, 0, 0}, false},
  {{"a large block is freed", FREE, 0, 0, 0}, true},
  {{"the large one went back to its own pool", ALLOCATE, 0, 64, 0}, true},
  {{"the small one went back to its own pool", ALLOCATE, 1, 16, 16}, false},
};

/**
 * A pool with a strict allocator in front of it.
 */
struct strict_pool {

  /**
   * The array of the pool.
   *
   * @var _Alignas(max_align_t) unsigned char memory[1024].
   */
  _Alignas(max_align_t) unsigned char memory[1024];

  /**
   * The pool.
   *
   * @var struct allocator_pool pool.
   */
  struct allocator_pool pool;

  /**
   * The strict allocator.
   *
   * @var struct allocator_strict strict.
   */
  struct allocator_strict strict;

  /**
   * The last mistake that it found.
   *
   * @var enum allocator_mistake mistake.
   */
  enum allocator_mistake mistake;
};

/**
 * Check that a pool starts, or not, as a case says.
 *
 * @param unsigned char *memory
 *   An array that starts at a multiple of 16.
 * @param const struct start_case *test
 *   The case. A number of 0 blocks means that the pool has to be refused.
 *
 * @return size_t
 *   0 when it does; otherwise 1.
 */
static size_t check_start(unsigned char *memory, const struct start_case *test) {
  struct allocator_pool pool;
  enum allocator_status expected_status = (test->expected_count == 0) ? ALLOCATOR_BAD_ARGUMENT : ALLOCATOR_OK;
  enum allocator_status status = allocator_pool_start(&pool, test->block_size, memory + test->offset, test->size);
  size_t block_count = (status == ALLOCATOR_OK) ? allocator_pool_capacity(&pool) : 0;
  bool is_right = status == expected_status && block_count == test->expected_count;
  return unit_test_report("allocator_pool_start()", test->name, is_right);
}

/**
 * Start a pool in each array of the table, and with something missing.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_start(void) {
  _Alignas(16) unsigned char memory[96];
  size_t failure_count = 0;
  for (size_t i = 0; i < sizeof(start_cases) / sizeof(start_cases[0]); i++) {
    failure_count += check_start(memory, &start_cases[i]);
  }
  struct allocator_pool pool;
  enum allocator_status no_pool_status = allocator_pool_start(NULL, 16, memory, sizeof(memory));
  enum allocator_status no_memory_status = allocator_pool_start(&pool, 16, NULL, sizeof(memory));
  failure_count += unit_test_report("allocator_pool_start()", "no pool", no_pool_status == ALLOCATOR_BAD_ARGUMENT);
  failure_count += unit_test_report("allocator_pool_start()", "no array", no_memory_status == ALLOCATOR_BAD_ARGUMENT);
  return failure_count;
}

/**
 * Give a pool a larger allocator that it has to refuse, and then two that are whole.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_set_larger(void) {
  _Alignas(16) unsigned char memory[32];
  struct allocator_pool pool;
  enum allocator_status start_status = allocator_pool_start(&pool, 16, memory, sizeof(memory));
  const struct allocator *plain = plain_allocator();
  struct allocator incomplete = *plain;
  incomplete.release = NULL;
  struct allocator own_functions = allocator_pool_functions(&pool);
  enum allocator_status null_status = allocator_pool_set_larger(&pool, NULL);
  enum allocator_status incomplete_status = allocator_pool_set_larger(&pool, &incomplete);
  enum allocator_status own_status = allocator_pool_set_larger(&pool, &own_functions);
  struct allocator other_functions = *plain;
  other_functions.context = &pool;
  enum allocator_status right_status = allocator_pool_set_larger(&pool, &other_functions);
  enum allocator_status second_status = allocator_pool_set_larger(&pool, plain);
  size_t failure_count = unit_test_report("allocator_pool_set_larger()", "no allocator is refused", null_status == ALLOCATOR_BAD_ARGUMENT);
  failure_count += unit_test_report("allocator_pool_set_larger()", "one that can't free is refused", incomplete_status == ALLOCATOR_BAD_ARGUMENT);
  failure_count += unit_test_report("allocator_pool_set_larger()", "the pool itself is refused", own_status == ALLOCATOR_BAD_ARGUMENT);
  failure_count += unit_test_report("allocator_pool_set_larger()", "other functions with the pool as their context are set after all that", start_status == ALLOCATOR_OK && right_status == ALLOCATOR_OK);
  failure_count += unit_test_report("allocator_pool_set_larger()", "a second one is refused", second_status == ALLOCATOR_TOO_LATE);
  return failure_count;
}

/**
 * Three pools, for blocks of 16, 32 and 64 bytes.
 */
struct pool_row {

  /**
   * Their arrays: a block of 64 bytes fits, wherever they start.
   *
   * @var unsigned char memory[3][80].
   */
  unsigned char memory[3][80];

  /**
   * The pools.
   *
   * @var struct allocator_pool pools[3].
   */
  struct allocator_pool pools[3];

  /**
   * The functions of each one.
   *
   * @var struct allocator functions[3].
   */
  struct allocator functions[3];
};

/**
 * Start three pools, none of which has a larger allocator.
 *
 * @param struct pool_row *row
 *   Gets the pools.
 *
 * @return bool
 *   True when they started.
 */
static bool start_pool_row(struct pool_row *row) {
  static const size_t block_sizes[3] = {16, 32, 64};
  bool is_started = true;
  for (size_t i = 0; i < 3; i++) {
    is_started = is_started && allocator_pool_start(&row->pools[i], block_sizes[i], row->memory[i], sizeof(row->memory[i])) == ALLOCATOR_OK;
    row->functions[i] = allocator_pool_functions(&row->pools[i]);
  }
  return is_started;
}

/**
 * Put two pools behind each other. A request that is too large for both would go round
 * without end.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_circle_of_two(void) {
  struct pool_row row;
  bool is_started = start_pool_row(&row);
  is_started = is_started && allocator_pool_set_larger(&row.pools[0], &row.functions[1]) == ALLOCATOR_OK;
  enum allocator_status status = allocator_pool_set_larger(&row.pools[1], &row.functions[0]);
  return unit_test_report("allocator_pool_set_larger()", "two pools can't stand behind each other", is_started && status == ALLOCATOR_BAD_ARGUMENT);
}

/**
 * Put three pools in a row, and try to close it to a circle.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_circle_of_three(void) {
  struct pool_row row;
  bool is_started = start_pool_row(&row);
  is_started = is_started && allocator_pool_set_larger(&row.pools[0], &row.functions[1]) == ALLOCATOR_OK;
  is_started = is_started && allocator_pool_set_larger(&row.pools[1], &row.functions[2]) == ALLOCATOR_OK;
  size_t failure_count = unit_test_report("allocator_pool_set_larger()", "three pools can stand in a row", is_started);
  enum allocator_status status = allocator_pool_set_larger(&row.pools[2], &row.functions[0]);
  failure_count += unit_test_report("allocator_pool_set_larger()", "the last of three can't go back to the first", status == ALLOCATOR_BAD_ARGUMENT);
  if (failure_count > 0) {
    return failure_count;
  }

  // The refusal leaves the last pool open for malloc().
  const struct allocator *plain = plain_allocator();
  status = allocator_pool_set_larger(&row.pools[2], plain);
  void *block = row.functions[0].allocate(1000, &row.pools[0]);
  failure_count = unit_test_report("allocator_pool_set_larger()", "a large request goes through the whole row", status == ALLOCATOR_OK && block != NULL);
  if (block != NULL) {
    row.functions[0].release(block, &row.pools[0]);
  }
  return failure_count;
}

/**
 * Give a pool a larger allocator after its first block.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_late_larger(void) {
  _Alignas(16) unsigned char memory[32];
  struct allocator_pool pool;
  enum allocator_status start_status = allocator_pool_start(&pool, 16, memory, sizeof(memory));
  struct allocator functions = allocator_pool_functions(&pool);
  void *block = functions.allocate(1, &pool);
  if (start_status != ALLOCATOR_OK || block == NULL) {
    return unit_test_report("allocator_pool_set_larger()", "a pool with a block", false);
  }
  functions.release(block, &pool);
  const struct allocator *plain = plain_allocator();
  enum allocator_status status = allocator_pool_set_larger(&pool, plain);
  const void *large_block = functions.allocate(17, &pool);
  return unit_test_report("allocator_pool_set_larger()", "after the first block, it is refused", status == ALLOCATOR_TOO_LATE && large_block == NULL);
}

/**
 * Start the pool of a script, with malloc() behind it when the script says so.
 *
 * @param struct allocator_pool *pool
 *   The pool.
 * @param const struct pool_script *script
 *   The script.
 * @param unsigned char *memory
 *   The array.
 *
 * @return bool
 *   True when it started.
 */
static bool start_script_pool(struct allocator_pool *pool, const struct pool_script *script, unsigned char *memory) {
  enum allocator_status status = allocator_pool_start(pool, script->block_size, memory, script->size);
  if (status == ALLOCATOR_OK && script->has_larger) {
    const struct allocator *plain = plain_allocator();
    status = allocator_pool_set_larger(pool, plain);
  }
  return status == ALLOCATOR_OK;
}

/**
 * Play the steps of a script, and look at the needed blocks after each one.
 *
 * @param struct allocator_pool *pool
 *   The pool, which was started.
 * @param const struct pool_script *script
 *   The script.
 * @param const unsigned char *memory
 *   The array of the pool.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t play_pool_steps(struct allocator_pool *pool, const struct pool_script *script, const unsigned char *memory) {
  struct allocator functions = allocator_pool_functions(pool);
  struct block_player player = create_block_player(script->subject, functions, memory, script->size);
  size_t needed_blocks = allocator_pool_needed_blocks(pool);
  char name[NAME_SIZE];
  (void)snprintf(name, sizeof(name), "%s: 0 without a block", script->subject); // The room is enough for each name.
  size_t failure_count = unit_test_report("allocator_pool_needed_blocks()", name, needed_blocks == 0);
  for (size_t i = 0; i < script->step_count; i++) {
    const struct pool_step *expected = &script->steps[i];
    failure_count += play_block_step(&player, &expected->step);
    needed_blocks = allocator_pool_needed_blocks(pool);
    (void)snprintf(name, sizeof(name), "%s: %s", script->subject, expected->step.name); // The same.
    failure_count += unit_test_report("allocator_pool_needed_blocks()", name, needed_blocks == expected->needed_blocks);
  }
  return failure_count;
}

/**
 * Play a script on a pool in an array of exactly its size. AddressSanitizer sees a write
 * behind it.
 *
 * @param const struct pool_script *script
 *   The script.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_script(const struct pool_script *script) {
  unsigned char *start = allocator_allocate(script->offset + script->size, 1);
  if (start == NULL) {
    return unit_test_report(script->subject, "the array", false);
  }
  unsigned char *memory = start + script->offset;
  struct allocator_pool pool;
  bool is_started = start_script_pool(&pool, script, memory);
  size_t failure_count = unit_test_report(script->subject, "the pool starts", is_started);
  if (is_started) {
    failure_count += play_pool_steps(&pool, script, memory);
  }
  allocator_free(start);
  return failure_count;
}

/**
 * Play every script.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_scripts(void) {
  size_t failure_count = 0;
  for (size_t i = 0; i < sizeof(scripts) / sizeof(scripts[0]); i++) {
    failure_count += test_script(&scripts[i]);
  }
  return failure_count;
}

/**
 * Play the steps in two pools.
 *
 * @param struct block_player *player
 *   The player of the first pool.
 * @param const struct pool_order *order
 *   Where the pools stand.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t play_two_pool_steps(struct block_player *player, const struct pool_order *order) {
  size_t failure_count = 0;
  for (size_t i = 0; i < sizeof(two_pool_steps) / sizeof(two_pool_steps[0]); i++) {
    struct block_step step = two_pool_steps[i].step;
    size_t start = (two_pool_steps[i].is_large) ? order->large_start : order->small_start;
    if (step.place != REFUSED) {
      step.place += start;
    }
    failure_count += play_block_step(player, &step);
  }
  return failure_count;
}

/**
 * Put a pool with blocks of 16 bytes in front of one with blocks of 64, both in one array.
 *
 * @param const struct pool_order *order
 *   Where they stand.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_two_pools(const struct pool_order *order) {
  _Alignas(16) unsigned char memory[SMALL_POOL_SIZE + LARGE_POOL_SIZE];
  struct allocator_pool small_pool;
  struct allocator_pool large_pool;
  bool is_started = (allocator_pool_start(&large_pool, 64, memory + order->large_start, LARGE_POOL_SIZE) == ALLOCATOR_OK);
  struct allocator large_functions = allocator_pool_functions(&large_pool);
  is_started = is_started && allocator_pool_start(&small_pool, 16, memory + order->small_start, SMALL_POOL_SIZE) == ALLOCATOR_OK;
  is_started = is_started && allocator_pool_set_larger(&small_pool, &large_functions) == ALLOCATOR_OK;
  if (!is_started) {
    return unit_test_report(order->name, "both pools start", false);
  }
  struct allocator functions = allocator_pool_functions(&small_pool);
  struct block_player player = create_block_player(order->name, functions, memory, sizeof(memory));
  size_t failure_count = play_two_pool_steps(&player, order);
  size_t small_count = allocator_pool_needed_blocks(&small_pool);
  size_t large_count = allocator_pool_needed_blocks(&large_pool);
  failure_count += unit_test_report(order->name, "each pool counts its own blocks", small_count == 2 && large_count == 2);
  return failure_count;
}

/**
 * Keep the kind of the last mistake: an allocator_report_function.
 *
 * @param const struct allocator_finding *finding
 *   What the strict allocator found.
 * @param void *context
 *   Where the mistake goes.
 */
static void keep_mistake(const struct allocator_finding *finding, void *context) {
  enum allocator_mistake *mistake = context;
  *mistake = finding->mistake;
}

/**
 * Start a pool of 128 bytes for each block, malloc() behind it, and a strict allocator in
 * front of it.
 *
 * @param struct strict_pool *both
 *   The pool and the strict allocator.
 *
 * @return bool
 *   True when both started.
 */
static bool start_strict_pool(struct strict_pool *both) {
  both->mistake = ALLOCATOR_NO_MISTAKE;
  const struct allocator *plain = plain_allocator();
  bool is_started = (allocator_pool_start(&both->pool, 128, both->memory, sizeof(both->memory)) == ALLOCATOR_OK);
  is_started = is_started && allocator_pool_set_larger(&both->pool, plain) == ALLOCATOR_OK;
  struct allocator pool_functions = allocator_pool_functions(&both->pool);
  is_started = is_started && allocator_strict_start(&both->strict, 1000, &pool_functions) == ALLOCATOR_OK;
  allocator_strict_set_report(&both->strict, keep_mistake, &both->mistake);
  return is_started;
}

/**
 * Make the two mistakes that a pool can't see, with a strict allocator in front of it.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_strict(void) {
  struct strict_pool both;
  bool is_started = start_strict_pool(&both);
  if (!is_started) {
    return unit_test_report("a strict allocator on a pool", "both start", false);
  }
  struct allocator functions = allocator_strict_functions(&both.strict);
  unsigned char *block = functions.allocate(20, functions.context);
  if (block == NULL) {
    return unit_test_report("a strict allocator on a pool", "a block", false);
  }
  functions.release(block + 4, functions.context);
  enum allocator_mistake inside_mistake = both.mistake;
  functions.release(block, functions.context);
  functions.release(block, functions.context);
  size_t mistake_count = allocator_strict_finish(&both.strict);
  size_t failure_count = unit_test_report("a strict allocator on a pool", "it finds a free inside a block", inside_mistake == ALLOCATOR_UNKNOWN_BLOCK);
  failure_count += unit_test_report("a strict allocator on a pool", "it finds a block that is freed twice", both.mistake == ALLOCATOR_USED_AFTER_FREE);
  failure_count += unit_test_report("a strict allocator on a pool", "it finds nothing else", mistake_count == 2);
  return failure_count;
}

/**
 * Start a pool as the other tests of this group do.
 *
 * @return size_t
 *   0 when it starts; otherwise 1, and none of them can run.
 */
static size_t test_right_start(void) {
  _Alignas(16) unsigned char memory[32];
  struct allocator_pool pool;
  enum allocator_status status = allocator_pool_start(&pool, 16, memory, sizeof(memory));
  return unit_test_report("allocator_pool_start()", "a right start", status == ALLOCATOR_OK);
}

/**
 * Hand an address to a pool that isn't one of its blocks, while there is no larger allocator.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_foreign_block(void) {
  _Alignas(16) unsigned char memory[32];
  _Alignas(16) unsigned char foreign_block[16] = {7};
  struct allocator_pool pool;
  enum allocator_status start_status = allocator_pool_start(&pool, 16, memory, sizeof(memory));
  if (start_status != ALLOCATOR_OK) {
    return unit_test_report("a block from elsewhere", "the pool starts", false);
  }
  struct allocator functions = allocator_pool_functions(&pool);
  const void *resized_block = functions.resize(foreign_block, 8, functions.context);
  size_t failure_count = unit_test_report("a block from elsewhere", "it gets no other size", resized_block == NULL);
  functions.release(foreign_block, functions.context);
  const void *first_block = functions.allocate(16, functions.context);
  failure_count += unit_test_report("a block from elsewhere", "it isn't freed, and the pool doesn't give it", first_block == memory && foreign_block[0] == 7);
  return failure_count;
}

/** {@inheritdoc} */
size_t run_pool_unit_tests(void) {
  size_t start_failures = test_right_start();
  if (start_failures > 0) {
    return start_failures;
  }
  size_t failure_count = test_start();
  failure_count += test_set_larger();
  failure_count += test_circle_of_two();
  failure_count += test_circle_of_three();
  failure_count += test_late_larger();
  failure_count += test_foreign_block();
  failure_count += test_scripts();
  failure_count += test_two_pools(&pool_orders[0]);
  failure_count += test_two_pools(&pool_orders[1]);
  failure_count += test_strict();
  size_t wrong_count = run_pool_calls(13, 1000000);
  failure_count += unit_test_report("three pools", "a million random calls: no byte has two owners, and every block is free at the end", wrong_count == 0);
  return failure_count;
}
