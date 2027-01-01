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
 * @file measure_unit_tests.c
 * @brief Test the bytes that a counter measures, their peak, and its two limits, also with
 *   other threads at work.
 */

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <test.h>
#include <test_threads.h>
#include "../include/allocator_arena.h"
#include "../include/allocator_counter.h"
#include "../include/allocator_counter_failures.h"
#include "../include/allocator_counter_limits.h"
#include "../include/allocator_strict.h"
#include "block_steps.h"
#include "busy_source.h"
#include "chosen_allocator.h"
#include "measure_unit_tests.h"

/**
 * The blocks of the steps by hand.
 */
#define SLOT_COUNT 3

/**
 * How many threads share a limit.
 */
#define THREAD_COUNT 8

/**
 * How many blocks each thread asks for, and the size of a block. The limit has room for
 * three of them at once.
 */
#define THREAD_STEPS 3000
#define THREAD_BLOCK_SIZE 100
#define THREAD_LIMIT 350

/**
 * One step of a program whose bytes are worked out by hand.
 */
struct hand_step {

  /**
   * Which of the blocks changes.
   *
   * @var size_t slot.
   */
  size_t slot;

  /**
   * Its new size, or 0 to free it.
   *
   * @var size_t size.
   */
  size_t size;

  /**
   * The bytes in use after it.
   *
   * @var size_t bytes.
   */
  size_t bytes;

  /**
   * The peak after it.
   *
   * @var size_t peak.
   */
  size_t peak;
};

/**
 * The steps: 350 bytes are the peak.
 */
static const struct hand_step hand_steps[] = {
  {0, 100, 100, 100},
  {1, 200, 300, 300},
  {0, 0, 200, 300},
  {2, 50, 250, 300},
  {1, 300, 350, 350},
  {1, 10, 60, 350},
  {0, 290, 350, 350},
  {2, 50, 350, 350},
  {2, 0, 300, 350},
  {0, 0, 10, 350},
  {1, 0, 0, 350},
};

/**
 * What a counter said about the steps by hand.
 */
struct hand_result {

  /**
   * How many requests failed.
   *
   * @var size_t failed_count.
   */
  size_t failed_count;

  /**
   * After how many steps the bytes or the peak were not the ones by hand.
   *
   * @var size_t wrong_count.
   */
  size_t wrong_count;

  /**
   * The peak at the end.
   *
   * @var size_t peak.
   */
  size_t peak;

  /**
   * The bytes and the blocks that are left at the end, together.
   *
   * @var size_t left_count.
   */
  size_t left_count;
};

/**
 * A step, and what a counter has to measure after it.
 */
struct measured_step {

  /**
   * The step.
   *
   * @var struct block_step step.
   */
  struct block_step step;

  /**
   * The limit for all blocks together during the step, in bytes.
   *
   * @var size_t limit.
   */
  size_t limit;

  /**
   * Which request the source refuses: 1 is its next one, and 0 none.
   *
   * @var size_t failing_request.
   */
  size_t failing_request;

  /**
   * The bytes in use after it.
   *
   * @var size_t bytes.
   */
  size_t bytes;

  /**
   * The peak after it.
   *
   * @var size_t peak.
   */
  size_t peak;
};

/**
 * Steps for one counter.
 */
struct measured_script {

  /**
   * What the steps show, for the lines of the test.
   *
   * @var const char *subject.
   */
  const char *subject;

  /**
   * The steps.
   *
   * @var const struct measured_step *steps.
   */
  const struct measured_step *steps;

  /**
   * The number of steps.
   *
   * @var size_t step_count.
   */
  size_t step_count;

  /**
   * How many of them ask for something. A request that is refused counts too.
   *
   * @var size_t call_count.
   */
  size_t call_count;
};

/**
 * Give one block several sizes at the limit of the total, then above it, and at last
 * without one.
 */
static const struct measured_step limit_steps[] = {
  {{"one byte more than the limit is refused", ALLOCATE, 0, 101, REFUSED}, 100, 0, 0, 0},
  {{"a block below it is given", ALLOCATE, 0, 60, ELSEWHERE}, 100, 0, 60, 60},
  {{"one byte more than is left is refused", ALLOCATE, 1, 41, REFUSED}, 100, 0, 60, 60},
  {{"one byte more for the block is refused, and it stays", RESIZE, 0, 101, REFUSED}, 100, 0, 60, 60},
  {{"a new size at the limit is given", RESIZE, 0, 100, ELSEWHERE}, 100, 0, 100, 100},
  {{"above the limit, a block can get smaller", RESIZE, 0, 50, ELSEWHERE}, 10, 0, 50, 100},
  {{"above the limit, it can keep its size", RESIZE, 0, 50, ELSEWHERE}, 10, 0, 50, 100},
  {{"above the limit, it can't get larger", RESIZE, 0, 51, REFUSED}, 10, 0, 50, 100},
  {{"above the limit, there is no other block", ALLOCATE, 1, 1, REFUSED}, 10, 0, 50, 100},
  {{"without a limit, a sum above SIZE_MAX is refused", ALLOCATE, 1, SIZE_MAX - 1, REFUSED}, SIZE_MAX, 0, 50, 100},
  {{"without a limit, any other one is given", ALLOCATE, 1, 1000, ELSEWHERE}, SIZE_MAX, 0, 1050, 1050},
  {{"the first block is freed", FREE, 0, 0, 0}, SIZE_MAX, 0, 1000, 1050},
  {{"the second one is freed", FREE, 1, 0, 0}, SIZE_MAX, 0, 0, 1050},
};

/**
 * Measure on a source that has no memory: first for the table, then for a block, then for
 * a new size.
 */
static const struct measured_step failing_steps[] = {
  {{"no memory for the table", ALLOCATE, 0, 10, REFUSED}, SIZE_MAX, 1, 0, 0},
  {{"no memory for the block", ALLOCATE, 0, 10, REFUSED}, SIZE_MAX, 2, 0, 0},
  {{"memory for both", ALLOCATE, 0, 10, ELSEWHERE}, SIZE_MAX, 0, 10, 10},
  {{"no memory for a new size: the old one still counts", RESIZE, 0, 20, REFUSED}, SIZE_MAX, 1, 10, 10},
  {{"the block is freed", FREE, 0, 0, 0}, SIZE_MAX, 0, 0, 10},
  {{"no byte stays claimed: the whole limit can be used", ALLOCATE, 0, 10, ELSEWHERE}, 10, 0, 10, 10},
  {{"the last block is freed", FREE, 0, 0, 0}, 10, 0, 0, 10},
};

/**
 * Every script.
 */
static const struct measured_script scripts[] = {
  {"the limit for the total", limit_steps, sizeof(limit_steps) / sizeof(limit_steps[0]), 11},
  {"a source without memory", failing_steps, sizeof(failing_steps) / sizeof(failing_steps[0]), 5},
};

/**
 * Ask for blocks with a limit of 50 bytes for each one.
 */
static const struct block_step block_limit_steps[] = {
  {"a block at the limit is given", ALLOCATE, 0, 50, ELSEWHERE},
  {"a second one is given too", ALLOCATE, 1, 50, ELSEWHERE},
  {"one byte more is refused", ALLOCATE, 2, 51, REFUSED},
  {"one byte more for a block is refused", RESIZE, 0, 51, REFUSED},
};

/**
 * Go on without that limit.
 */
static const struct block_step no_block_limit_steps[] = {
  {"without the limit, a larger one is given", RESIZE, 0, 51, ELSEWHERE},
  {"the first block is freed", FREE, 0, 0, 0},
  {"the second one is freed", FREE, 1, 0, 0},
};

/**
 * A step, and what another thread asks for while the source is at work on it.
 */
struct crowded_step {

  /**
   * The step.
   *
   * @var struct block_step step.
   */
  struct block_step step;

  /**
   * What the other thread asks for, in bytes. It never gets it.
   *
   * @var size_t asked_size.
   */
  size_t asked_size;

  /**
   * The bytes in use after the step.
   *
   * @var size_t bytes.
   */
  size_t bytes;
};

/**
 * The steps, with a limit of 100 bytes.
 */
static const struct crowded_step crowded_steps[] = {
  {{"during a request for 60, another 60 are refused", ALLOCATE, 0, 60, ELSEWHERE}, 60, 60},
  {{"during a new size of 90, another 11 are refused", RESIZE, 0, 90, ELSEWHERE}, 11, 90},
  {{"during a free, the 90 still count, and another 11 are refused", FREE, 0, 0, 0}, 11, 0},
};

/**
 * A counter that measures, on a source with another thread at work.
 */
struct busy_counter {

  /**
   * The source.
   *
   * @var struct busy_source busy.
   */
  struct busy_source busy;

  /**
   * The counter.
   *
   * @var struct allocator_counter counter.
   */
  struct allocator_counter counter;

  /**
   * The counter as an allocator, which the other thread uses too.
   *
   * @var struct allocator functions.
   */
  struct allocator functions;
};

/**
 * A busy counter on an arena. An arena gives the first free place, so the other thread
 * gets the same address each time.
 */
struct busy_arena {

  /**
   * The array of the arena.
   *
   * @var unsigned char memory[10000].
   */
  unsigned char memory[10000];

  /**
   * The arena.
   *
   * @var struct allocator_arena arena.
   */
  struct allocator_arena arena;

  /**
   * The counter.
   *
   * @var struct busy_counter measured.
   */
  struct busy_counter measured;
};

/**
 * What the threads share.
 */
struct shared_limit {

  /**
   * The counter with the limit.
   *
   * @var struct allocator_counter counter.
   */
  struct allocator_counter counter;

  /**
   * Where the blocks come from.
   *
   * @var struct allocator functions.
   */
  struct allocator functions;

  /**
   * The bytes that all threads have.
   *
   * @var atomic_size_t given_bytes.
   */
  atomic_size_t given_bytes;

  /**
   * How many times they had more than the limit.
   *
   * @var atomic_size_t passed_count.
   */
  atomic_size_t passed_count;
};

/**
 * Give a block another size.
 *
 * @param const struct allocator *functions
 *   Where the block comes from.
 * @param void **block
 *   The block, or NULL when there is none yet. It stays as it is when the request
 *   fails.
 * @param size_t size
 *   The new size in bytes, or 0 to free it.
 *
 * @return size_t
 *   1 when the request failed; otherwise 0.
 */
static size_t change_block(const struct allocator *functions, void **block, size_t size) {
  if (size == 0) {
    // There is none when the request for it failed.
    if (*block != NULL) {
      functions->release(*block, functions->context);
    }
    *block = NULL;
    return 0;
  }
  void *new_block = NULL;
  if (*block == NULL) {
    new_block = functions->allocate(size, functions->context);
  } else {
    new_block = functions->resize(*block, size, functions->context);
  }
  if (new_block == NULL) {
    return 1;
  }
  *block = new_block;
  return 0;
}

/**
 * Run the steps by hand with a counter that was just started.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 *
 * @return struct hand_result
 *   What it said.
 */
static struct hand_result run_hand_steps(struct allocator_counter *counter) {
  struct allocator functions = allocator_counter_functions(counter);
  void *blocks[SLOT_COUNT] = {NULL, NULL, NULL};
  struct hand_result result = {.failed_count = 0, .wrong_count = 0};
  for (size_t i = 0; i < sizeof(hand_steps) / sizeof(hand_steps[0]); i++) {
    result.failed_count += change_block(&functions, &blocks[hand_steps[i].slot], hand_steps[i].size);
    size_t bytes = allocator_counter_bytes(counter);
    size_t peak = allocator_counter_peak(counter);
    bool is_right = bytes == hand_steps[i].bytes && peak == hand_steps[i].peak;
    result.wrong_count += is_right ? 0 : 1;
  }
  result.peak = allocator_counter_peak(counter);
  result.left_count = allocator_counter_bytes(counter);
  result.left_count += allocator_counter_blocks(counter);
  return result;
}

/**
 * Compare the bytes and the peak with those by hand.
 *
 * @return size_t
 *   0 when the test passed; otherwise 1.
 */
static size_t test_by_hand(void) {
  const struct allocator *plain = plain_allocator();
  struct allocator_counter counter;

  // A local variable holds anything before its start.
  memset(&counter, 0x5A, sizeof(counter));
  enum allocator_status status = allocator_counter_start_measuring(&counter, plain);
  if (status != ALLOCATOR_OK) {
    return unit_test_report("the bytes and their peak", "the counter starts", false);
  }
  struct hand_result result = run_hand_steps(&counter);
  return unit_test_report("the bytes and their peak", "as worked out by hand", result.failed_count == 0 && result.wrong_count == 0);
}

/**
 * Run the steps by hand again, with the limit at their peak, and one byte below it.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_limit_at_peak(void) {
  const struct allocator *plain = plain_allocator();
  struct allocator_counter counter;
  struct allocator_counter lower_counter;
  bool is_started = (allocator_counter_start_measuring(&counter, plain) == ALLOCATOR_OK);
  is_started = is_started && allocator_counter_limit_total(&counter, 350) == ALLOCATOR_OK;
  is_started = is_started && allocator_counter_start_measuring(&lower_counter, plain) == ALLOCATOR_OK;
  is_started = is_started && allocator_counter_limit_total(&lower_counter, 349) == ALLOCATOR_OK;
  if (!is_started) {
    return unit_test_report("the limit at the peak", "both counters start", false);
  }
  struct hand_result result = run_hand_steps(&counter);
  size_t failure_count = unit_test_report("the limit at the peak", "every request is given", result.failed_count == 0 && result.wrong_count == 0);

  // The block of 200 bytes doesn't get its 300. So 300 is the peak, and later there is room.
  result = run_hand_steps(&lower_counter);
  failure_count += unit_test_report("the limit one byte below the peak", "the two requests at the peak fail", result.failed_count == 2 && result.peak <= 349);
  failure_count += unit_test_report("the limit one byte below the peak", "nothing is left", result.left_count == 0);
  return failure_count;
}

/**
 * Play a step with its limit and its failure, and compare what is measured after it.
 *
 * @param struct block_player *player
 *   The player of the counter.
 * @param struct allocator_counter *counter
 *   The counter.
 * @param struct allocator_counter *source
 *   Its source, which can fail.
 * @param const struct measured_step *expected
 *   The step.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t play_measured_step(struct block_player *player, struct allocator_counter *counter, struct allocator_counter *source, const struct measured_step *expected) {
  enum allocator_status limit_status = allocator_counter_limit_total(counter, expected->limit);
  allocator_counter_fail_once(source, expected->failing_request);
  size_t failure_count = play_block_step(player, &expected->step);
  size_t bytes = allocator_counter_bytes(counter);
  size_t peak = allocator_counter_peak(counter);
  failure_count += unit_test_report("allocator_counter_limit_total()", expected->step.name, limit_status == ALLOCATOR_OK);
  failure_count += unit_test_report("allocator_counter_bytes()", expected->step.name, bytes == expected->bytes);
  failure_count += unit_test_report("allocator_counter_peak()", expected->step.name, peak == expected->peak);
  return failure_count;
}

/**
 * Play a script with a counter that measures, on another one that can fail.
 *
 * @param const struct measured_script *script
 *   The script.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_script(const struct measured_script *script) {
  const struct allocator *plain = plain_allocator();
  struct allocator_counter source;
  struct allocator_counter counter;
  bool is_started = (allocator_counter_start(&source, plain) == ALLOCATOR_OK);
  struct allocator source_functions = allocator_counter_functions(&source);
  is_started = is_started && allocator_counter_start_measuring(&counter, &source_functions) == ALLOCATOR_OK;
  if (!is_started) {
    return unit_test_report(script->subject, "both counters start", false);
  }
  struct allocator functions = allocator_counter_functions(&counter);
  struct block_player player = create_block_player(script->subject, functions, NULL, 0);
  size_t failure_count = 0;
  for (size_t i = 0; i < script->step_count; i++) {
    failure_count += play_measured_step(&player, &counter, &source, &script->steps[i]);
  }
  size_t call_count = allocator_counter_calls(&counter);
  size_t left_count = allocator_counter_blocks(&source);
  failure_count += unit_test_report(script->subject, "a request that is refused counts too", call_count == script->call_count);
  failure_count += unit_test_report(script->subject, "nothing is left at the source, not even the table", left_count == 0);
  return failure_count;
}

/**
 * Set a limit for one block, and take it away.
 *
 * @param const char *subject
 *   The kind of counter.
 * @param struct allocator_counter *counter
 *   The counter, which was just started.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_block_limit(const char *subject, struct allocator_counter *counter) {
  struct allocator functions = allocator_counter_functions(counter);
  struct block_player player = create_block_player(subject, functions, NULL, 0);
  enum allocator_status limit_status = allocator_counter_limit_block(counter, 50);
  size_t failure_count = unit_test_report("allocator_counter_limit_block()", subject, limit_status == ALLOCATOR_OK);
  enum allocator_status zero_status = allocator_counter_limit_block(counter, 0);
  failure_count += unit_test_report("allocator_counter_limit_block() with 0 is refused, and the limit stays", subject, zero_status == ALLOCATOR_BAD_ARGUMENT);
  failure_count += play_block_steps(&player, block_limit_steps, sizeof(block_limit_steps) / sizeof(block_limit_steps[0]));
  limit_status = allocator_counter_limit_block(counter, ALLOCATOR_NO_LIMIT);
  failure_count += unit_test_report("allocator_counter_limit_block() without a limit", subject, limit_status == ALLOCATOR_OK);
  failure_count += play_block_steps(&player, no_block_limit_steps, sizeof(no_block_limit_steps) / sizeof(no_block_limit_steps[0]));
  return failure_count;
}

/**
 * Set a limit for one block in both kinds of counters.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_block_limits(void) {
  const struct allocator *plain = plain_allocator();
  struct allocator_counter counter;
  enum allocator_status status = allocator_counter_start(&counter, plain);
  if (status != ALLOCATOR_OK) {
    return unit_test_report("a counter that doesn't measure", "it starts", false);
  }
  size_t failure_count = test_block_limit("a counter that doesn't measure", &counter);
  status = allocator_counter_start_measuring(&counter, plain);
  if (status != ALLOCATOR_OK) {
    return failure_count + unit_test_report("a counter that measures", "it starts", false);
  }
  return failure_count + test_block_limit("a counter that measures", &counter);
}

/**
 * Set a limit of 0 for all bytes: it is refused, and the limit from before stays. Then take the
 * limit away.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_total_limits(void) {
  const struct allocator *plain = plain_allocator();
  struct allocator_counter counter;
  bool is_started = (allocator_counter_start_measuring(&counter, plain) == ALLOCATOR_OK);
  is_started = is_started && allocator_counter_limit_total(&counter, 50) == ALLOCATOR_OK;
  enum allocator_status zero_status = allocator_counter_limit_total(&counter, 0);
  struct allocator functions = allocator_counter_functions(&counter);
  void *refused_block = functions.allocate(51, functions.context);
  void *block = functions.allocate(50, functions.context);
  enum allocator_status no_status = allocator_counter_limit_total(&counter, ALLOCATOR_NO_LIMIT);
  void *second_block = functions.allocate(51, functions.context);
  size_t failure_count = unit_test_report("allocator_counter_limit_total()", "a limit of 0 is refused", is_started && zero_status == ALLOCATOR_BAD_ARGUMENT);
  failure_count += unit_test_report("allocator_counter_limit_total()", "after that, the limit from before stays", refused_block == NULL && block != NULL);
  failure_count += unit_test_report("allocator_counter_limit_total()", "ALLOCATOR_NO_LIMIT takes the limit away", no_status == ALLOCATOR_OK && second_block != NULL);
  void *blocks[] = {refused_block, block, second_block};
  for (size_t i = 0; i < sizeof(blocks) / sizeof(blocks[0]); i++) {
    if (blocks[i] != NULL) {
      functions.release(blocks[i], functions.context);
    }
  }
  return failure_count;
}

/**
 * Ask a counter for bytes that doesn't measure.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_without_measuring(void) {
  const struct allocator *plain = plain_allocator();
  struct allocator_counter counter;
  enum allocator_status refused_status = allocator_counter_start_measuring(NULL, plain);
  enum allocator_status start_status = allocator_counter_start(&counter, plain);
  struct allocator functions = allocator_counter_functions(&counter);
  enum allocator_status limit_status = allocator_counter_limit_total(&counter, 1);
  void *block = functions.allocate(50, functions.context);
  size_t bytes = allocator_counter_bytes(&counter);
  size_t peak = allocator_counter_peak(&counter);
  size_t failure_count = unit_test_report("allocator_counter_start_measuring()", "no counter is refused", refused_status == ALLOCATOR_BAD_ARGUMENT);
  failure_count += unit_test_report("a counter that doesn't measure", "it has no limit for the total", start_status == ALLOCATOR_OK && limit_status == ALLOCATOR_BAD_ARGUMENT && block != NULL);
  failure_count += unit_test_report("a counter that doesn't measure", "it knows no bytes", bytes == SIZE_MAX && peak == SIZE_MAX);
  if (block != NULL) {
    functions.release(block, functions.context);
  }
  return failure_count;
}

/**
 * Give an address that is no block another size, and free it.
 *
 * @param const struct allocator *functions
 *   The allocator that has never given it.
 *
 * @return void*
 *   What the allocator gives for the new size, or NULL.
 */
static void* use_unknown_address(const struct allocator *functions) {
  int number = 0;
  void *resized = functions->resize(&number, 100, functions->context);
  functions->release(&number, functions->context);
  return resized;
}

/**
 * Use an address that is no block while a counter has one block of 10 bytes. The table must
 * not give away the place of that block.
 *
 * @param struct allocator_counter *counter
 *   A counter that measures, without a block.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t check_unknown_address(struct allocator_counter *counter) {
  struct allocator functions = allocator_counter_functions(counter);
  void *block = functions.allocate(10, functions.context);
  if (block == NULL) {
    return unit_test_report("an address that is no block", "there is a block beside it", false);
  }
  const void *resized = use_unknown_address(&functions);
  size_t bytes = allocator_counter_bytes(counter);
  functions.release(block, functions.context);
  size_t last_bytes = allocator_counter_bytes(counter);
  size_t failure_count = unit_test_report("an address that is no block", "the caller gets NULL for a new size", resized == NULL);
  failure_count += unit_test_report("an address that is no block", "only the block beside it is measured, until it is freed", bytes == 10 && last_bytes == 0);
  return failure_count;
}

/**
 * Put a counter before a strict allocator, and give it an address that is no block.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_unknown_block(void) {
  const struct allocator *plain = plain_allocator();
  struct allocator_strict strict;
  struct allocator_counter counter;
  bool is_started = (allocator_strict_start(&strict, 0, plain) == ALLOCATOR_OK);
  struct allocator strict_functions = allocator_strict_functions(&strict);
  is_started = is_started && allocator_counter_start_measuring(&counter, &strict_functions) == ALLOCATOR_OK;
  if (!is_started) {
    return unit_test_report("an address that is no block", "both of them start", false);
  }
  size_t failure_count = check_unknown_address(&counter);
  size_t mistake_count = allocator_strict_finish(&strict);
  failure_count += unit_test_report("an address that is no block", "the source gets it each time, and tells it", mistake_count == 2);
  return failure_count;
}

/**
 * Start a counter that measures on a source with another thread at work.
 *
 * @param struct busy_counter *measured
 *   The counter and the source.
 * @param const struct allocator *source
 *   Where the blocks of the busy source come from.
 *
 * @return bool
 *   True when it started.
 */
static bool start_busy_counter(struct busy_counter *measured, const struct allocator *source) {
  struct allocator busy_functions = start_busy_source(&measured->busy, source);
  enum allocator_status status = allocator_counter_start_measuring(&measured->counter, &busy_functions);
  measured->functions = allocator_counter_functions(&measured->counter);
  measured->busy.front = measured->functions;
  return status == ALLOCATOR_OK;
}

/**
 * Let another thread ask for a block while the source works on a request. Only one of the
 * two is within the limit.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_two_requests(void) {
  const struct allocator *plain = plain_allocator();
  struct busy_counter measured;
  bool is_started = start_busy_counter(&measured, plain);
  is_started = is_started && allocator_counter_limit_total(&measured.counter, 100) == ALLOCATOR_OK;
  if (!is_started) {
    return unit_test_report("two threads at the limit", "the counter starts", false);
  }
  struct block_player player = create_block_player("two threads at the limit", measured.functions, NULL, 0);
  size_t failure_count = 0;
  for (size_t i = 0; i < sizeof(crowded_steps) / sizeof(crowded_steps[0]); i++) {
    measured.busy.asked_count = 1;
    measured.busy.asked_size = crowded_steps[i].asked_size;
    failure_count += play_block_step(&player, &crowded_steps[i].step);
    size_t bytes = allocator_counter_bytes(&measured.counter);
    size_t other_count = free_busy_blocks(&measured.busy);
    failure_count += unit_test_report("the bytes of two threads", crowded_steps[i].step.name, bytes == crowded_steps[i].bytes && other_count == 0);
  }
  return failure_count;
}

/**
 * Start a busy counter on an arena, and ask it for a block of 40 bytes.
 *
 * @param struct busy_arena *crowded
 *   The arena and the counter.
 *
 * @return void*
 *   The block, or NULL when something failed.
 */
static void* start_busy_arena(struct busy_arena *crowded) {
  bool is_started = (allocator_arena_start(&crowded->arena, crowded->memory, sizeof(crowded->memory)) == ALLOCATOR_OK);
  struct allocator pieces = allocator_arena_functions(&crowded->arena);
  is_started = is_started && start_busy_counter(&crowded->measured, &pieces);
  if (!is_started) {
    return NULL;
  }
  const struct allocator *functions = &crowded->measured.functions;
  return functions->allocate(40, functions->context);
}

/**
 * Let another thread get the old address of a block at the moment when the source has
 * moved it.
 *
 * @param bool is_giving_back
 *   True when the other thread frees its block at once.
 * @param size_t other_bytes
 *   The bytes that it still has after that.
 * @param const char *name
 *   What is tested.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_old_address(bool is_giving_back, size_t other_bytes, const char *name) {
  struct busy_arena crowded;
  void *block = start_busy_arena(&crowded);
  if (block == NULL) {
    return unit_test_report("an old address: there is a block", name, false);
  }
  uintptr_t old_address = (uintptr_t)block;
  struct busy_counter *measured = &crowded.measured;
  measured->busy.asked_count = 1;
  measured->busy.asked_size = 30;
  measured->busy.is_giving_back = is_giving_back;
  const void *resized = measured->functions.resize(block, 70, measured->functions.context);
  size_t bytes = allocator_counter_bytes(&measured->counter);
  size_t failure_count = unit_test_report("an old address: another thread gets it", name, measured->busy.last_address == old_address);
  failure_count += unit_test_report("an old address: the sizes aren't mixed up", name, resized != NULL && bytes == 70 + other_bytes);
  size_t other_count = free_busy_blocks(&measured->busy);
  bytes = allocator_counter_bytes(&measured->counter);
  failure_count += unit_test_report("an old address: the other thread has its block", name, other_count == (other_bytes > 0));
  failure_count += unit_test_report("an old address: the block has its new size", name, bytes == 70);
  return failure_count;
}

/**
 * Let another thread get the address of a block right after its free, twice, and give
 * it back each time.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_freed_address(void) {
  struct busy_arena crowded;
  void *block = start_busy_arena(&crowded);
  if (block == NULL) {
    return unit_test_report("a freed address", "there is a block", false);
  }
  uintptr_t freed_address = (uintptr_t)block;
  struct busy_counter *measured = &crowded.measured;
  measured->busy.asked_count = 2;
  measured->busy.asked_size = 50;
  measured->busy.is_giving_back = true;
  measured->busy.is_late = true;
  measured->functions.release(block, measured->functions.context);
  size_t bytes = allocator_counter_bytes(&measured->counter);
  size_t peak = allocator_counter_peak(&measured->counter);
  size_t failure_count = unit_test_report("a freed address", "another thread gets it", measured->busy.last_address == freed_address);

  // The 40 count until the free is done, and each time the 50 come and go.
  failure_count += unit_test_report("a freed address", "the sizes aren't mixed up", peak == 90 && bytes == 0);
  return failure_count;
}

/**
 * Let another thread take every place of the table while the source refuses a new size of
 * a block. The record of the block still has its place.
 *
 * @param struct busy_counter *measured
 *   The counter, on a source that doesn't give a block for a larger table.
 * @param void *block
 *   A block of 10 bytes, the only one of the counter.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t check_full_table(struct busy_counter *measured, void *block) {
  measured->busy.asked_count = BUSY_BLOCK_COUNT;
  measured->busy.asked_size = 1;
  measured->busy.is_refusing = true;
  const void *resized = measured->functions.resize(block, 20, measured->functions.context);
  size_t bytes = allocator_counter_bytes(&measured->counter);
  size_t other_count = free_busy_blocks(&measured->busy);
  bool is_full = other_count > 0 && other_count < BUSY_BLOCK_COUNT;
  size_t failure_count = unit_test_report("a full table", "another thread gets no more places", resized == NULL && is_full);
  failure_count += unit_test_report("a full table", "the old block is still measured", bytes == 10 + other_count);
  return failure_count;
}

/**
 * Fill the table of a counter, and look at what is left.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_full_table(void) {
  const struct allocator *plain = plain_allocator();
  struct allocator_counter small_source;
  struct busy_counter measured;
  bool is_started = (allocator_counter_start(&small_source, plain) == ALLOCATOR_OK);
  struct allocator small_functions = allocator_counter_functions(&small_source);
  is_started = is_started && start_busy_counter(&measured, &small_functions);
  if (!is_started) {
    return unit_test_report("a full table", "both of them start", false);
  }
  void *block = measured.functions.allocate(10, measured.functions.context);
  if (block == NULL) {
    return unit_test_report("a full table", "there is a block", false);
  }

  // The first table is there, and a larger one takes more than 100 bytes.
  enum allocator_status limit_status = allocator_counter_limit_block(&small_source, 100);
  size_t failure_count = check_full_table(&measured, block);
  measured.functions.release(block, measured.functions.context);
  size_t bytes = allocator_counter_bytes(&measured.counter);
  size_t left_count = allocator_counter_blocks(&small_source);
  failure_count += unit_test_report("a full table", "nothing is left", limit_status == ALLOCATOR_OK && bytes == 0 && left_count == 0);
  return failure_count;
}

/**
 * Ask for blocks and free them, and look at what all threads have together.
 *
 * @param void *argument
 *   The struct shared_limit.
 *
 * @return size_t
 *   0.
 */
static size_t use_shared_limit(void *argument) {
  struct shared_limit *shared = argument;
  for (size_t i = 0; i < THREAD_STEPS; i++) {
    void *block = shared->functions.allocate(THREAD_BLOCK_SIZE, shared->functions.context);
    if (block != NULL) {
      size_t given_bytes = atomic_fetch_add(&shared->given_bytes, THREAD_BLOCK_SIZE) + THREAD_BLOCK_SIZE;
      if (given_bytes > THREAD_LIMIT) {
        atomic_fetch_add(&shared->passed_count, 1);
      }
      atomic_fetch_sub(&shared->given_bytes, THREAD_BLOCK_SIZE);
      shared->functions.release(block, shared->functions.context);
    }
  }
  return 0;
}

/**
 * Start the counter that the threads share.
 *
 * @param struct shared_limit *shared
 *   What they share.
 *
 * @return bool
 *   True when it started.
 */
static bool start_shared_limit(struct shared_limit *shared) {
  const struct allocator *plain = plain_allocator();
  bool is_started = (allocator_counter_start_measuring(&shared->counter, plain) == ALLOCATOR_OK);
  is_started = is_started && allocator_counter_limit_total(&shared->counter, THREAD_LIMIT) == ALLOCATOR_OK;
  shared->functions = allocator_counter_functions(&shared->counter);
  atomic_init(&shared->given_bytes, 0);
  atomic_init(&shared->passed_count, 0);
  return is_started;
}

/**
 * Let eight threads want more than the limit.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_threads(void) {
  struct shared_limit shared;
  bool is_started = start_shared_limit(&shared);
  if (!is_started) {
    return unit_test_report("eight threads and a limit", "the counter starts", false);
  }
  void *arguments[THREAD_COUNT];
  for (size_t i = 0; i < THREAD_COUNT; i++) {
    arguments[i] = &shared;
  }
  size_t failed_count = unit_test_run_threads(use_shared_limit, arguments, THREAD_COUNT);
  size_t passed_count = atomic_load(&shared.passed_count);
  size_t bytes = allocator_counter_bytes(&shared.counter);
  size_t peak = allocator_counter_peak(&shared.counter);
  size_t failure_count = unit_test_report("eight threads and a limit", "all of them start and end", failed_count == 0);
  failure_count += unit_test_report("eight threads and a limit", "the limit is never passed", passed_count == 0 && peak <= THREAD_LIMIT);
  failure_count += unit_test_report("eight threads and a limit", "nothing is left", bytes == 0 && peak > 0);
  return failure_count;
}

/**
 * Start a counter that measures as the other tests of this group do.
 *
 * @return size_t
 *   0 when it starts; otherwise 1, and none of them can run.
 */
static size_t test_right_start(void) {
  struct allocator_counter counter;
  const struct allocator *plain = plain_allocator();
  enum allocator_status status = allocator_counter_start_measuring(&counter, plain);
  return unit_test_report("allocator_counter_start_measuring()", "a right start", status == ALLOCATOR_OK);
}

/** {@inheritdoc} */
size_t run_measure_unit_tests(void) {
  size_t start_failures = test_right_start();
  if (start_failures > 0) {
    return start_failures;
  }
  size_t failure_count = test_by_hand();
  failure_count += test_limit_at_peak();
  failure_count += test_script(&scripts[0]);
  failure_count += test_script(&scripts[1]);
  failure_count += test_block_limits();
  failure_count += test_total_limits();
  failure_count += test_without_measuring();
  failure_count += test_unknown_block();
  failure_count += test_two_requests();
  failure_count += test_old_address(false, 30, "it keeps the block");
  failure_count += test_old_address(true, 0, "it frees the block at once");
  failure_count += test_freed_address();
  failure_count += test_full_table();
  failure_count += test_threads();
  return failure_count;
}
