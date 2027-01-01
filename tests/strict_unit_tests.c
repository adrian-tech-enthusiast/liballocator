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
 * @file strict_unit_tests.c
 * @brief The tests of the strict allocator on right programs, at its limits and without
 *   memory.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <test.h>
#include "../include/allocator_arena.h"
#include "../include/allocator_counter.h"
#include "../include/allocator_counter_failures.h"
#include "../include/allocator_strict.h"
#include "chosen_allocator.h"
#include "marked_block.h"
#include "strict_unit_tests.h"

/**
 * The room for the name of a check.
 */
#define NAME_SIZE 128

/**
 * How many blocks the test frees that looks at those that are kept back, and what each of
 * them takes with its guards.
 */
#define FREED_COUNT 5
#define FREED_SIZE (100 + GUARDS_SIZE)

/**
 * The bytes of the guard on each side of a block, as in src/allocator_strict_marks.h, and of
 * both.
 */
#define GUARD_BYTES (2 * _Alignof(max_align_t))
#define GUARDS_SIZE (2 * GUARD_BYTES)

/**
 * More than all tests need, so that every freed block is kept back.
 */
#define LARGE_KEPT_SIZE 100000

/**
 * A strict allocator whose blocks come from malloc(), through a counter that sees
 * them.
 */
struct strict_setup {

  /**
   * The counter behind the strict allocator.
   *
   * @var struct allocator_counter counter.
   */
  struct allocator_counter counter;

  /**
   * The strict allocator.
   *
   * @var struct allocator_strict strict.
   */
  struct allocator_strict strict;

  /**
   * Its functions.
   *
   * @var struct allocator functions.
   */
  struct allocator functions;

  /**
   * How many findings there are of each kind of mistake.
   *
   * @var size_t finding_counts[ALLOCATOR_BLOCK_LEFT + 1].
   */
  size_t finding_counts[ALLOCATOR_BLOCK_LEFT + 1];

  /**
   * The request of the last finding.
   *
   * @var size_t last_request_number.
   */
  size_t last_request_number;

  /**
   * The mistake of the last finding.
   *
   * @var enum allocator_mistake last_mistake.
   */
  enum allocator_mistake last_mistake;

  /**
   * A block that is freed once more while a mistake is told, or NULL.
   *
   * @var void *block_to_free.
   */
  void *block_to_free;
};

/**
 * Count a finding. When the test asks for it, free a block at this moment, as
 * another thread could.
 *
 * @param const struct allocator_finding *finding
 *   The finding.
 * @param void *context
 *   The struct strict_setup.
 */
static void count_finding(const struct allocator_finding *finding, void *context) {
  struct strict_setup *setup = context;
  setup->finding_counts[finding->mistake]++;
  setup->last_request_number = finding->request_number;
  setup->last_mistake = finding->mistake;
  void *block = setup->block_to_free;
  if (block != NULL) {
    setup->block_to_free = NULL;
    setup->functions.release(block, setup->functions.context);
  }
}

/**
 * A function that makes a later request of a counter fail.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param size_t call_number
 *   Which request it is, counted from now on.
 */
typedef void (*failure_function)(struct allocator_counter *counter, size_t call_number);

/**
 * How many freed blocks fit into the bytes that are kept back.
 */
struct kept_case {

  /**
   * What is tested.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * How many bytes are kept back.
   *
   * @var size_t kept_size.
   */
  size_t kept_size;

  /**
   * How many blocks that has to be, fewer than FREED_COUNT.
   *
   * @var size_t kept_count.
   */
  size_t kept_count;
};

/**
 * The sizes around those of one, three and four blocks.
 */
static const struct kept_case kept_cases[] = {
  {"room for three", 3 * FREED_SIZE, 3},
  {"one byte less than three need", 3 * FREED_SIZE - 1, 2},
  {"one byte less than four need", 4 * FREED_SIZE - 1, 3},
  {"one byte less than one needs", FREED_SIZE - 1, 0},
  {"none", 0, 0},
};

/**
 * Start a strict allocator on a counter.
 *
 * @param struct strict_setup *setup
 *   Gets both.
 * @param size_t kept_size
 *   How many bytes of freed blocks are kept back.
 *
 * @return size_t
 *   0 when both are started; otherwise 1.
 */
static size_t start_setup(struct strict_setup *setup, size_t kept_size) {
  memset(setup->finding_counts, 0, sizeof(setup->finding_counts));
  setup->last_request_number = 0;
  setup->last_mistake = ALLOCATOR_NO_MISTAKE;
  setup->block_to_free = NULL;
  struct allocator counting;
  bool is_counting = start_plain_counter(&setup->counter, &counting);
  enum allocator_status strict_status = allocator_strict_start(&setup->strict, kept_size, &counting);
  allocator_strict_set_report(&setup->strict, count_finding, setup);
  setup->functions = allocator_strict_functions(&setup->strict);
  if (!is_counting || strict_status != ALLOCATOR_OK) {
    return unit_test_report("the strict allocator", "it starts", false);
  }
  return 0;
}

/**
 * Finish a strict allocator, and check that it went well.
 *
 * @param struct strict_setup *setup
 *   The strict allocator.
 * @param size_t expected_count
 *   The mistakes that there have to be.
 * @param const char *name
 *   What was tested.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t finish_setup(struct strict_setup *setup, size_t expected_count, const char *name) {
  size_t mistake_count = allocator_strict_finish(&setup->strict);
  size_t block_count = allocator_counter_blocks(&setup->counter);
  size_t failure_count = unit_test_report("the number of mistakes", name, mistake_count == expected_count);
  failure_count += unit_test_report("the source has every block back", name, block_count == 0);
  return failure_count;
}

/**
 * Start a strict allocator, and then again with sources that are refused.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_start(void) {
  struct allocator_strict strict;
  const struct allocator *plain = plain_allocator();
  struct allocator without_resize = *plain;
  without_resize.resize = NULL;
  enum allocator_status first_status = allocator_strict_start(&strict, 0, plain);
  struct allocator own_functions = allocator_strict_functions(&strict);
  enum allocator_status strict_status = allocator_strict_start(NULL, 0, plain);
  enum allocator_status source_status = allocator_strict_start(&strict, 0, &without_resize);
  enum allocator_status own_status = allocator_strict_start(&strict, 0, &own_functions);
  size_t failure_count = unit_test_report("allocator_strict_start()", "no strict allocator is refused", strict_status == ALLOCATOR_BAD_ARGUMENT);
  failure_count += unit_test_report("allocator_strict_start()", "a source that can't resize is refused", source_status == ALLOCATOR_BAD_ARGUMENT);
  failure_count += unit_test_report("allocator_strict_start()", "the strict allocator itself is refused as its source", first_status == ALLOCATOR_OK && own_status == ALLOCATOR_BAD_ARGUMENT);
  return failure_count;
}

/**
 * Change each byte of both guards of a block, from the nearest to the farthest, and look for
 * mistakes after each change.
 *
 * @param struct strict_setup *setup
 *   The strict allocator.
 * @param unsigned char *block
 *   The block.
 * @param size_t size
 *   Its size in bytes.
 *
 * @return size_t
 *   How many changes were not told at once, each one once.
 */
static size_t change_guards(struct strict_setup *setup, unsigned char *block, size_t size) {
  unsigned char *before = block - GUARD_BYTES;
  size_t wrong_count = 0;
  for (size_t i = 0; i < GUARD_BYTES; i++) {
    before[GUARD_BYTES - 1 - i] ^= 1;
    size_t before_count = allocator_strict_check(&setup->strict);
    block[size + i] ^= 1;
    size_t behind_count = allocator_strict_check(&setup->strict);
    bool is_told = before_count == 2 * i + 1 && behind_count == 2 * i + 2;
    wrong_count += is_told ? 0 : 1;
  }
  return wrong_count;
}

/**
 * Damage each byte of both guards of a block of 13 bytes.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_guards(void) {
  struct strict_setup setup;
  size_t failure_count = start_setup(&setup, LARGE_KEPT_SIZE);
  unsigned char *block = setup.functions.allocate(13, setup.functions.context);
  if (block == NULL) {
    return failure_count + unit_test_report("a byte of a guard", "there is a block", false);
  }
  size_t wrong_count = change_guards(&setup, block, 13);
  bool is_right_kind = setup.finding_counts[ALLOCATOR_WRITTEN_BEFORE] == GUARD_BYTES && setup.finding_counts[ALLOCATOR_WRITTEN_BEHIND] == GUARD_BYTES;
  failure_count += unit_test_report("a byte of a guard", "each one is told once", wrong_count == 0 && is_right_kind);
  setup.functions.release(block, setup.functions.context);
  failure_count += finish_setup(&setup, 2 * GUARD_BYTES, "nothing in a guard is told a second time");
  return failure_count;
}

/**
 * Write on both sides of a block, and look for both mistakes at once.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_both_sides(void) {
  struct strict_setup setup;
  size_t failure_count = start_setup(&setup, LARGE_KEPT_SIZE);
  unsigned char *block = setup.functions.allocate(13, setup.functions.context);
  if (block == NULL) {
    return failure_count + unit_test_report("a write on both sides of a block", "there is a block", false);
  }
  unsigned char *before = block - 1;
  before[0] ^= 1;
  block[13] ^= 1;
  size_t mistake_count = allocator_strict_check(&setup.strict);
  failure_count += unit_test_report("a write on both sides of a block", "the one before it is told first", mistake_count == 2 && setup.last_mistake == ALLOCATOR_WRITTEN_BEHIND);
  setup.functions.release(block, setup.functions.context);
  failure_count += finish_setup(&setup, 2, "a write on both sides of a block is told once");
  return failure_count;
}

/**
 * Damage each byte of a freed block, one after the other.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_freed_bytes(void) {
  struct strict_setup setup;
  size_t failure_count = start_setup(&setup, LARGE_KEPT_SIZE);
  unsigned char *block = setup.functions.allocate(13, setup.functions.context);
  if (block == NULL) {
    return failure_count + unit_test_report("a byte of a freed block", "there is a block", false);
  }
  setup.functions.release(block, setup.functions.context);
  size_t wrong_count = 0;
  for (size_t i = 0; i < 13; i++) {
    block[i] ^= 1;
    size_t mistake_count = allocator_strict_check(&setup.strict);
    wrong_count += (mistake_count == i + 1) ? 0 : 1;
  }
  size_t told_count = setup.finding_counts[ALLOCATOR_WRITTEN_AFTER_FREE];
  failure_count += unit_test_report("a byte of a freed block", "each one is told once", wrong_count == 0 && told_count == 13);
  failure_count += finish_setup(&setup, 13, "nothing in a freed block is told a second time");
  return failure_count;
}

/**
 * Allocate the blocks that a test frees one after the other.
 *
 * @param const struct strict_setup *setup
 *   The strict allocator.
 * @param unsigned char *blocks_out[FREED_COUNT]
 *   Receives the blocks, of 100 bytes each.
 *
 * @return size_t
 *   How many of them are missing.
 */
static size_t allocate_blocks(const struct strict_setup *setup, unsigned char *blocks_out[FREED_COUNT]) {
  size_t missing_count = 0;
  for (size_t i = 0; i < FREED_COUNT; i++) {
    blocks_out[i] = setup->functions.allocate(100, setup->functions.context);
    missing_count += (blocks_out[i] == NULL) ? 1 : 0;
  }
  return missing_count;
}

/**
 * Free five blocks of the same size, and count those that are kept back.
 *
 * @param const struct kept_case *test
 *   How many bytes are kept back, and how many blocks that has to be.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_kept_count(const struct kept_case *test) {
  struct strict_setup setup;
  size_t failure_count = start_setup(&setup, test->kept_size);
  unsigned char *blocks[FREED_COUNT];
  size_t missing_count = allocate_blocks(&setup, blocks);
  if (missing_count > 0) {
    return failure_count + unit_test_report("there are five blocks", test->name, false);
  }
  for (size_t i = 0; i < FREED_COUNT; i++) {
    setup.functions.release(blocks[i], setup.functions.context);
  }

  // As long as there is a block, the counter also sees the table.
  size_t block_count = allocator_counter_blocks(&setup.counter);
  size_t expected_count = (test->kept_count > 0) ? test->kept_count + 1 : 0;
  failure_count += unit_test_report("the blocks that are kept back", test->name, block_count == expected_count);
  failure_count += finish_setup(&setup, 0, test->name);
  return failure_count;
}

/**
 * Damage a freed block, and free others until it goes back to the source: only then the
 * damage is told.
 *
 * @param const struct kept_case *test
 *   How many bytes are kept back, and how many blocks that has to be: at least 1.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_oldest_block(const struct kept_case *test) {
  struct strict_setup setup;
  size_t failure_count = start_setup(&setup, test->kept_size);
  unsigned char *blocks[FREED_COUNT];
  size_t missing_count = allocate_blocks(&setup, blocks);
  if (missing_count > 0) {
    return failure_count + unit_test_report("there are five blocks", test->name, false);
  }
  setup.functions.release(blocks[0], setup.functions.context);
  blocks[0][50] = 0;
  size_t freed_count = 1;
  while (setup.finding_counts[ALLOCATOR_WRITTEN_AFTER_FREE] == 0 && freed_count < FREED_COUNT) {
    setup.functions.release(blocks[freed_count], setup.functions.context);
    freed_count++;
  }
  failure_count += unit_test_report("the oldest block goes first", test->name, freed_count == test->kept_count + 1);
  for (size_t i = freed_count; i < FREED_COUNT; i++) {
    setup.functions.release(blocks[i], setup.functions.context);
  }
  char name[NAME_SIZE];
  (void)snprintf(name, sizeof(name), "a write into the oldest block, %s", test->name); // Each name fits.
  failure_count += finish_setup(&setup, 1, name);
  return failure_count;
}

/**
 * Keep back as many bytes as each case says.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_kept_blocks(void) {
  size_t failure_count = 0;
  for (size_t i = 0; i < sizeof(kept_cases) / sizeof(kept_cases[0]); i++) {
    failure_count += test_kept_count(&kept_cases[i]);
    if (kept_cases[i].kept_count > 0) {
      failure_count += test_oldest_block(&kept_cases[i]);
    }
  }
  return failure_count;
}

/**
 * Ask for two blocks, and for another size of the first one. Stop when there is no memory.
 *
 * @param const struct allocator *functions
 *   Where the blocks come from.
 * @param struct marked_block *blocks
 *   Receives the two blocks. Those that are missing stay without bytes.
 *
 * @return enum allocator_job_result
 *   How it ended. ALLOCATOR_JOB_WRONG when the bytes of a block are wrong.
 */
static enum allocator_job_result use_two_blocks(const struct allocator *functions, struct marked_block *blocks) {
  for (size_t i = 0; i < 2; i++) {
    unsigned char *bytes = functions->allocate(10, functions->context);
    if (bytes == NULL) {
      return ALLOCATOR_JOB_FAILED;
    }
    size_t lost_count = renew_marked_block(&blocks[i], bytes, 10, 'a');
    if (lost_count != 0) {
      return ALLOCATOR_JOB_WRONG;
    }
  }
  unsigned char *bytes = functions->resize(blocks[0].bytes, 300, functions->context);
  if (bytes == NULL) {
    size_t wrong_count = count_wrong_bytes(&blocks[0]);
    return (wrong_count == 0) ? ALLOCATOR_JOB_FAILED : ALLOCATOR_JOB_WRONG;
  }
  size_t wrong_count = renew_marked_block(&blocks[0], bytes, 300, 'b');
  return (wrong_count == 0) ? ALLOCATOR_JOB_DONE : ALLOCATOR_JOB_WRONG;
}

/**
 * Make three requests, and free every block, however far it came.
 *
 * @param const struct allocator *functions
 *   Where the blocks come from.
 *
 * @return enum allocator_job_result
 *   How it ended.
 */
static enum allocator_job_result use_three_requests(const struct allocator *functions) {
  struct marked_block blocks[2] = {{NULL, 0, 0}, {NULL, 0, 0}};
  enum allocator_job_result result = use_two_blocks(functions, blocks);
  for (size_t i = 0; i < 2; i++) {
    if (blocks[i].bytes != NULL) {
      functions->release(blocks[i].bytes, functions->context);
    }
  }
  return result;
}

/**
 * Let the source refuse each of its requests in turn.
 *
 * @param failure_function fail
 *   The function that sets the failure.
 * @param const char *name
 *   What is tested.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_no_memory(failure_function fail, const char *name) {
  size_t failure_count = 0;
  enum allocator_job_result result = ALLOCATOR_JOB_FAILED;
  size_t call_number = 1;
  while (result == ALLOCATOR_JOB_FAILED && call_number <= 10) {
    struct strict_setup setup;
    failure_count += start_setup(&setup, LARGE_KEPT_SIZE);
    fail(&setup.counter, call_number);
    result = use_three_requests(&setup.functions);
    char round_name[NAME_SIZE];
    (void)snprintf(round_name, sizeof(round_name), "%s: request %zu", name, call_number); // Each name fits.
    failure_count += finish_setup(&setup, 0, round_name);
    call_number++;
  }

  // The source gives the table and three blocks. So the fifth failure never comes.
  failure_count += unit_test_report("the source refuses each request once", name, result == ALLOCATOR_JOB_DONE && call_number == 6);
  return failure_count;
}

/**
 * Let requests fail, and look at the number of the next one.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_request_numbers(void) {
  struct strict_setup setup;
  size_t failure_count = start_setup(&setup, 0);
  int number = 0;
  const void *unknown_block = setup.functions.resize(&number, 1, setup.functions.context);
  allocator_counter_fail_from(&setup.counter, 1);
  const void *refused_block = setup.functions.allocate(1, setup.functions.context);
  allocator_counter_fail_none(&setup.counter);
  const void *huge_block = setup.functions.allocate(SIZE_MAX - 1, setup.functions.context);
  void *block = setup.functions.allocate(1, setup.functions.context);
  if (block == NULL) {
    return failure_count + unit_test_report("the number of a request", "there is a block", false);
  }
  bool is_refused = unknown_block == NULL && refused_block == NULL && huge_block == NULL;
  size_t mistake_count = allocator_strict_finish(&setup.strict);
  failure_count += unit_test_report("the number of a request", "the unknown block and the last one are told", is_refused && mistake_count == 2);
  failure_count += unit_test_report("the number of a request", "three that failed count too", setup.last_request_number == 4);
  setup.functions.release(block, setup.functions.context);
  failure_count += finish_setup(&setup, 2, "a block can be freed after the end");
  return failure_count;
}

/**
 * Ask for the largest sizes. With the guards, a size could go round to a small
 * one.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_largest_sizes(void) {
  struct strict_setup setup;
  size_t failure_count = start_setup(&setup, 0);
  const void *largest_block = setup.functions.allocate(SIZE_MAX - 1, setup.functions.context);
  const void *large_block = setup.functions.allocate(SIZE_MAX - GUARDS_SIZE, setup.functions.context);
  size_t call_count = allocator_counter_calls(&setup.counter);
  bool is_refused = largest_block == NULL && large_block == NULL && call_count == 0;
  failure_count += unit_test_report("a size that is too large with the guards", "the source is never asked", is_refused);

  // One byte less fits. The first request is the one for the table.
  allocator_counter_fail_once(&setup.counter, 2);
  const void *fitting_block = setup.functions.allocate(SIZE_MAX - GUARDS_SIZE - 1, setup.functions.context);
  call_count = allocator_counter_calls(&setup.counter);
  failure_count += unit_test_report("the largest size that fits", "the source is asked", fitting_block == NULL && call_count == 2);
  failure_count += finish_setup(&setup, 0, "the largest sizes");
  return failure_count;
}

/**
 * Free a block a second time while the first free still looks at it, as two
 * threads can.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_free_during_free(void) {
  struct strict_setup setup;
  size_t failure_count = start_setup(&setup, LARGE_KEPT_SIZE);
  unsigned char *block = setup.functions.allocate(8, setup.functions.context);
  if (block == NULL) {
    return failure_count + unit_test_report("two threads free the same block", "there is a block", false);
  }
  block[8] = 0;
  setup.block_to_free = block;
  setup.functions.release(block, setup.functions.context);
  bool is_told = setup.finding_counts[ALLOCATOR_WRITTEN_BEHIND] == 1 && setup.finding_counts[ALLOCATOR_USED_AFTER_FREE] == 1;
  failure_count += unit_test_report("two threads free the same block", "the second one is told", is_told);
  failure_count += finish_setup(&setup, 2, "two threads free the same block");
  return failure_count;
}

/**
 * A strict allocator that keeps nothing back, on an arena, with a counter between them.
 */
struct strict_arena {

  /**
   * The array of the arena.
   *
   * @var unsigned char memory[20000].
   */
  unsigned char memory[20000];

  /**
   * The arena.
   *
   * @var struct allocator_arena arena.
   */
  struct allocator_arena arena;

  /**
   * The counter, which sees each block of the arena.
   *
   * @var struct allocator_counter counter.
   */
  struct allocator_counter counter;

  /**
   * The strict allocator.
   *
   * @var struct allocator_strict strict.
   */
  struct allocator_strict strict;
};

/**
 * Start a strict allocator on an arena.
 *
 * @param struct strict_arena *all
 *   Gets both, and the counter between them.
 *
 * @return bool
 *   True when all are started.
 */
static bool start_strict_arena(struct strict_arena *all) {
  bool is_started = (allocator_arena_start(&all->arena, all->memory, sizeof(all->memory)) == ALLOCATOR_OK);
  struct allocator pieces = allocator_arena_functions(&all->arena);
  is_started = is_started && allocator_counter_start(&all->counter, &pieces) == ALLOCATOR_OK;
  struct allocator counting = allocator_counter_functions(&all->counter);
  is_started = is_started && allocator_strict_start(&all->strict, 0, &counting) == ALLOCATOR_OK;
  return is_started;
}

/**
 * Free blocks when the source gives the address of the last freed one again. An
 * arena does so at once.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_same_address(void) {
  struct strict_arena all;
  bool is_started = start_strict_arena(&all);
  if (!is_started) {
    return unit_test_report("an address that is given again", "all of them start", false);
  }
  struct allocator functions = allocator_strict_functions(&all.strict);
  void *first_block = functions.allocate(50, functions.context);
  void *second_block = functions.allocate(50, functions.context);
  uintptr_t first_address = (uintptr_t)first_block;
  functions.release(first_block, functions.context);
  void *third_block = functions.allocate(50, functions.context);
  size_t failure_count = unit_test_report("an address that is given again", "the arena gives it", third_block != NULL && (uintptr_t)third_block == first_address);
  functions.release(second_block, functions.context);

  // While the third block is in use, the arena has given it and the table.
  size_t block_count = allocator_counter_blocks(&all.counter);
  failure_count += unit_test_report("an address that is given again", "another freed block goes back", block_count == 2);
  functions.release(third_block, functions.context);
  size_t mistake_count = allocator_strict_finish(&all.strict);
  size_t left_count = allocator_counter_blocks(&all.counter);
  failure_count += unit_test_report("an address that is given again", "nothing is left at the end", mistake_count == 0 && left_count == 0);
  return failure_count;
}

/**
 * Write behind a block that is never freed. Nobody looks at it again but the end.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_damaged_block_left(void) {
  struct strict_setup setup;
  size_t failure_count = start_setup(&setup, LARGE_KEPT_SIZE);
  unsigned char *block = setup.functions.allocate(10, setup.functions.context);
  if (block == NULL) {
    return failure_count + unit_test_report("a damaged block that is left", "there is a block", false);
  }
  block[10] ^= 1;
  size_t mistake_count = allocator_strict_finish(&setup.strict);
  bool is_told = setup.finding_counts[ALLOCATOR_WRITTEN_BEHIND] == 1 && setup.finding_counts[ALLOCATOR_BLOCK_LEFT] == 1;
  failure_count += unit_test_report("a damaged block that is left", "both mistakes are told at the end", mistake_count == 2 && is_told);
  setup.functions.release(block, setup.functions.context);
  failure_count += finish_setup(&setup, 2, "a damaged block that is left");
  return failure_count;
}

/**
 * End twice while a block is left, as after each group of tests, and then with one more.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_second_end(void) {
  struct strict_setup setup;
  size_t failure_count = start_setup(&setup, LARGE_KEPT_SIZE);
  void *first_block = setup.functions.allocate(10, setup.functions.context);
  size_t first_count = allocator_strict_finish(&setup.strict);
  size_t second_count = allocator_strict_finish(&setup.strict);
  void *second_block = setup.functions.allocate(10, setup.functions.context);
  size_t third_count = allocator_strict_finish(&setup.strict);
  size_t told_count = setup.finding_counts[ALLOCATOR_BLOCK_LEFT];
  if (first_block == NULL || second_block == NULL) {
    return failure_count + unit_test_report("a second end", "there are two blocks", false);
  }
  failure_count += unit_test_report("a second end", "a block that is left counts once", first_count == 1 && second_count == 1);
  failure_count += unit_test_report("a second end", "a block that is left later counts too", third_count == 2 && told_count == 2);
  setup.functions.release(first_block, setup.functions.context);
  setup.functions.release(second_block, setup.functions.context);
  failure_count += finish_setup(&setup, 2, "a second end");
  return failure_count;
}

/**
 * End, give the block that is left another size, and end again: the new size is a new block.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_end_after_new_size(void) {
  struct strict_setup setup;
  size_t failure_count = start_setup(&setup, LARGE_KEPT_SIZE);
  void *block = setup.functions.allocate(10, setup.functions.context);
  if (block == NULL) {
    return failure_count + unit_test_report("an end after a new size", "there is a block", false);
  }
  size_t first_count = allocator_strict_finish(&setup.strict);
  void *larger_block = setup.functions.resize(block, 20, setup.functions.context);
  if (larger_block == NULL) {
    return failure_count + unit_test_report("an end after a new size", "the block gets larger", false);
  }
  size_t second_count = allocator_strict_finish(&setup.strict);
  bool is_right = first_count == 1 && second_count == 2 && setup.last_request_number == 2;
  failure_count += unit_test_report("an end after a new size", "the block is told again, with the number of its new size", is_right);
  setup.functions.release(larger_block, setup.functions.context);
  return failure_count + finish_setup(&setup, 2, "an end after a new size");
}

/**
 * Make a block larger. Behind the bytes that it keeps, it is filled like a new one.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_new_part(void) {
  struct strict_setup setup;
  size_t failure_count = start_setup(&setup, LARGE_KEPT_SIZE);
  uint32_t *numbers = setup.functions.allocate(2 * sizeof(uint32_t), setup.functions.context);
  if (numbers == NULL) {
    return failure_count + unit_test_report("the new part of a larger block", "there is a block", false);
  }
  numbers[0] = 1;
  numbers[1] = 2;
  uint32_t *more_numbers = setup.functions.resize(numbers, 4 * sizeof(uint32_t), setup.functions.context);
  if (more_numbers == NULL) {
    return failure_count + unit_test_report("the new part of a larger block", "the block gets larger", false);
  }
  failure_count += unit_test_report("the new part of a larger block", "the old part keeps its bytes", more_numbers[0] == 1 && more_numbers[1] == 2);
  failure_count += unit_test_report("the new part of a larger block", "it has the bytes of a new block", more_numbers[2] == 0x7FFA5A5AU && more_numbers[3] == 0x7FFA5A5AU);
  setup.functions.release(more_numbers, setup.functions.context);
  return failure_count + finish_setup(&setup, 0, "the new part of a larger block");
}

/**
 * Ask for another size of a block that was freed, and of an array that is no block.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_new_size_of_no_block(void) {
  struct strict_setup setup;
  size_t failure_count = start_setup(&setup, LARGE_KEPT_SIZE);
  void *block = setup.functions.allocate(10, setup.functions.context);
  if (block == NULL) {
    return failure_count + unit_test_report("another size", "there is a block", false);
  }
  setup.functions.release(block, setup.functions.context);
  const void *after_free = setup.functions.resize(block, 5, setup.functions.context);
  failure_count += unit_test_report("another size", "a block that was freed gives NULL", after_free == NULL);
  int number = 0;
  const void *unknown = setup.functions.resize(&number, 5, setup.functions.context);
  failure_count += unit_test_report("another size", "an address that is no block gives NULL", unknown == NULL);
  return failure_count + finish_setup(&setup, 2, "another size of no block");
}

/**
 * Make a mistake without a function that is told.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_without_report(void) {
  struct allocator_strict strict;
  const struct allocator *plain = plain_allocator();
  enum allocator_status start_status = allocator_strict_start(&strict, 0, plain);
  struct allocator functions = allocator_strict_functions(&strict);
  int unknown_block = 0;
  functions.release(&unknown_block, functions.context);
  size_t mistake_count = allocator_strict_finish(&strict);
  return unit_test_report("without a function that is told", "the mistake is counted", start_status == ALLOCATOR_OK && mistake_count == 1);
}

/**
 * Start a strict allocator as the other tests of this group do.
 *
 * @return size_t
 *   0 when it starts; otherwise 1, and none of them can run.
 */
static size_t test_right_start(void) {
  struct allocator_strict strict;
  const struct allocator *plain = plain_allocator();
  enum allocator_status status = allocator_strict_start(&strict, 0, plain);
  return unit_test_report("allocator_strict_start()", "a right start", status == ALLOCATOR_OK);
}

/** {@inheritdoc} */
size_t run_strict_unit_tests(void) {
  size_t start_failures = test_right_start();
  if (start_failures > 0) {
    return start_failures;
  }
  size_t failure_count = test_start();
  failure_count += test_guards();
  failure_count += test_both_sides();
  failure_count += test_freed_bytes();
  failure_count += test_kept_blocks();
  failure_count += test_no_memory(allocator_counter_fail_once, "one request fails");
  failure_count += test_no_memory(allocator_counter_fail_from, "all later requests fail too");
  failure_count += test_request_numbers();
  failure_count += test_largest_sizes();
  failure_count += test_free_during_free();
  failure_count += test_same_address();
  failure_count += test_damaged_block_left();
  failure_count += test_second_end();
  failure_count += test_end_after_new_size();
  failure_count += test_new_part();
  failure_count += test_new_size_of_no_block();
  failure_count += test_without_report();
  return failure_count;
}
