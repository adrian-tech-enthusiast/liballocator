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
 * @file allocator_counter.h
 * @brief An allocator that counts, and shows what a program does when there is no memory.
 *
 * It stands before another allocator, its source, and hands each call on. So a test sees whether a
 * block is left, and what a program does without memory. A block is the source's own: nothing is
 * added, and Valgrind sees which bytes nobody set.
 *
 * Most tests need only what stands here. Two more headers have the rest:
 * 1. allocator_counter_failures.h, for special cases, makes one chosen call fail, or runs a job in
 *    one way only.
 * 2. allocator_counter_limits.h measures the bytes in use, and sets limits for them.
 *
 * The counts are right with several threads. A test that makes a chosen call fail runs on one
 * thread, or another call would be the n-th each time.
 *
 * Each call costs some nanoseconds more than without the counter. All threads change the same
 * counts, so they wait for each other when they allocate many small blocks at the same time: two
 * threads can then take longer than one. A program that allocates once for each task, and not for
 * each item, doesn't notice it.
 *
 * What NULL and SIZE_MAX mean stands in allocator_type.h, for all headers.
 */

#ifndef ALLOCATOR_COUNTER_H
#define ALLOCATOR_COUNTER_H

#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include "allocator_block_table.h"
#include "allocator_job.h"
#include "allocator_status_codes.h"
#include "allocator_type.h"

/**
 * A counter. The program declares one, and it has to stay as long as the program uses memory. Its
 * fields are for the library only.
 */
struct allocator_counter {

  /**
   * Where the blocks come from.
   *
   * @var struct allocator source.
   */
  struct allocator source;

  /**
   * The blocks in use.
   *
   * @var atomic_size_t block_count.
   */
  atomic_size_t block_count;

  /**
   * The calls that asked for memory so far.
   *
   * @var atomic_size_t call_count.
   */
  atomic_size_t call_count;

  /**
   * The first call that fails, counted from the start.
   *
   * @var atomic_size_t first_failure.
   */
  atomic_size_t first_failure;

  /**
   * The last call that fails, or 0 when none does.
   *
   * @var atomic_size_t last_failure.
   */
  atomic_size_t last_failure;

  /**
   * The largest block that is given, in bytes.
   *
   * @var atomic_size_t block_limit.
   */
  atomic_size_t block_limit;

  /**
   * True when the counter knows the size of each block. Otherwise the fields below stay as they
   * are.
   *
   * @var bool is_measuring.
   */
  bool is_measuring;

  /**
   * The size of each block. Its lock guards the fields below, too.
   *
   * @var struct allocator_block_table table.
   */
  struct allocator_block_table table;

  /**
   * The most bytes that may be in use at the same time.
   *
   * @var size_t total_limit.
   */
  size_t total_limit;

  /**
   * The bytes in use, and those that the source is asked for at this moment.
   *
   * @var size_t claimed_bytes.
   */
  size_t claimed_bytes;

  /**
   * The bytes in use.
   *
   * @var atomic_size_t bytes.
   */
  atomic_size_t bytes;

  /**
   * The most bytes that were in use at any time.
   *
   * @var atomic_size_t peak.
   */
  atomic_size_t peak;
};

/**
 * Start a counter in front of malloc(), and set it as the allocator of the program. It is the first
 * thing that a test does, because allocator_set() has to come before the first block.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 *
 * @return enum allocator_status
 *   ALLOCATOR_OK when every block of the program goes through the counter from now on.
 *   ALLOCATOR_TOO_LATE when an allocator is set or a block was asked for already.
 *   ALLOCATOR_BAD_ARGUMENT when the counter is NULL, or in a build without malloc().
 */
enum allocator_status allocator_counter_install(struct allocator_counter *counter);

/**
 * Give the counter of the program: the same one in each file, for a program that counts all of its
 * blocks. So a test program needs no counter of its own:
 *
 *   struct allocator_counter *counter = allocator_counter_of_program();
 *   if (allocator_counter_install(counter) != ALLOCATOR_OK) {
 *     return EXIT_FAILURE;
 *   }
 *
 * @return struct allocator_counter*
 *   The counter, which stays as long as the program. It counts nothing before it is installed or
 *   started.
 */
struct allocator_counter* allocator_counter_of_program(void);

/**
 * Give the number of blocks in use. At the end of a program, it is what was never freed.
 *
 * A number near SIZE_MAX means that more blocks were freed than given: one was freed twice, or came
 * from elsewhere. SIZE_MAX itself is one block too many, two are SIZE_MAX - 1, and so on.
 *
 * @param const struct allocator_counter *counter
 *   The counter.
 *
 * @return size_t
 *   The number of blocks; SIZE_MAX for NULL too.
 */
size_t allocator_counter_blocks(const struct allocator_counter *counter);

/**
 * Give the number of blocks in use, as allocator_counter_blocks() does, to a caller that
 * doesn't know this library and only hands a context on: a test runner such as
 * unit_test_run_groups() of libtest, which finds the test that leaves a block.
 *
 * @param const void *context
 *   The counter.
 *
 * @return size_t
 *   The number of blocks; SIZE_MAX for NULL.
 */
size_t allocator_counter_blocks_of_context(const void *context);

/**
 * Give the number of calls that asked for memory: for a new block or for another size, also when
 * they failed. A call that the library refuses for its size never arrives here.
 *
 * @param const struct allocator_counter *counter
 *   The counter.
 *
 * @return size_t
 *   The number of calls; SIZE_MAX for NULL.
 */
size_t allocator_counter_calls(const struct allocator_counter *counter);

/**
 * Room for any text of a struct allocator_counter_result, with its closing zero byte.
 */
#define ALLOCATOR_COUNTER_TEXT_SIZE 320

/**
 * What a run without memory has shown, for the line of a test.
 */
struct allocator_counter_result {

  /**
   * True when no round was wrong, and the job asked for memory as often as it has to.
   *
   * @var bool is_right.
   */
  bool is_right;

  /**
   * The same in words, also when it is right.
   *
   * @var char text[ALLOCATOR_COUNTER_TEXT_SIZE].
   */
  char text[ALLOCATOR_COUNTER_TEXT_SIZE];
};

/**
 * A job for allocator_counter_fail_both_ways(), and how often it has to ask for memory.
 */
struct allocator_counter_job {

  /**
   * The job.
   *
   * @var allocator_job_function run.
   */
  allocator_job_function run;

  /**
   * Handed to the job as it is.
   *
   * @var void *context.
   */
  void *context;

  /**
   * How often the job asks for memory when it gets all of it. 0 when the test doesn't know the
   * number, because it changes with the libraries below the job. The first way finds it out then,
   * and the second one has to come to the same.
   *
   * @var size_t request_count.
   */
  size_t request_count;

  /**
   * The most rounds of each way when request_count is 0, so that a job that never gets done has an
   * end. It has to be larger than the number of requests. With a known number it isn't read: one
   * round more than that is enough.
   *
   * @var size_t most_rounds.
   */
  size_t most_rounds;
};

/**
 * Run a job again and again without memory, in two ways: first each of its requests fails alone,
 * the first one in round 1, the second one in round 2, and so on. Then each one fails with all
 * after it, as in a program that has used up its memory. In the last round of each way the job has
 * all its memory.
 *
 *   const struct allocator_counter_job job = {.run = decode_list, .request_count = 3};
 *   struct allocator_counter_result result = allocator_counter_fail_both_ways(counter, &job);
 *   failure_count += unit_test_report("json_decode()", result.is_right, result.text);
 *
 * When all is right, the text is "requests for memory that fail, alone and with all after them: 3".
 * Otherwise it tells about both ways, because a mistake often shows in one of them only: "requests
 * for memory that fail alone: 3; wrong rounds: 1, the first is round 2. With all after them: 3".
 * With the number of a round, allocator_counter_fail_once() brings it back in the first way, and
 * allocator_counter_fail_from() in the second one.
 *
 * A round is wrong
 * - when a request failed, and the job gives something else than ALLOCATOR_JOB_FAILED;
 * - when none failed, and the job gives something else than ALLOCATOR_JOB_DONE;
 * - when a block is left that wasn't there before the round;
 * - when fewer blocks are in use than before the run: the job freed one twice;
 * - when it is the first one, and the job asks this counter for nothing: then its memory comes from
 *   elsewhere, and nothing was tested.
 *
 * Afterwards no call fails because of its number any more, also when one was to fail before. The
 * limits of allocator_counter_limits.h stay. They have to leave the job room to succeed: a limit
 * that it reaches refuses a request in the last round too, and this round is wrong then. The job
 * may use several threads, but no other thread may use the counter during the run.
 * allocator_stress_run() tries more ways to fail, and takes longer.
 *
 * @param struct allocator_counter *counter
 *   The counter, from which the job gets its memory.
 * @param const struct allocator_counter_job *job
 *   The job.
 *
 * @return struct allocator_counter_result
 *   What it has shown. It is wrong also for a job that asks for no memory at all. Without a
 *   counter, a job or its function nothing runs, and the text says what is missing.
 */
struct allocator_counter_result allocator_counter_fail_both_ways(struct allocator_counter *counter, const struct allocator_counter_job *job);

/**
 * Start a counter in front of any allocator, with nothing counted and no call that fails. For the
 * usual case, malloc(), there is allocator_counter_install().
 *
 * Start it once. After a second start it knows none of its blocks any more: the memory of its table
 * is lost, and its numbers are wrong.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param const struct allocator *source
 *   Where the blocks come from, which is copied and was started before. NULL stands for malloc().
 *   The counter's own functions are refused: it would ask itself without end. So would two
 *   allocators that get each other's functions, and that isn't noticed.
 *
 * @return enum allocator_status
 *   ALLOCATOR_OK when it is started. ALLOCATOR_BAD_ARGUMENT when the counter is NULL, when the
 *   source lacks a function or is the counter itself, or when it is NULL in a build without
 *   malloc().
 */
enum allocator_status allocator_counter_start(struct allocator_counter *counter, const struct allocator *source);

/**
 * Give a counter as an allocator, for allocator_set() or as the source of another one.
 *
 * @param struct allocator_counter *counter
 *   The counter, which was started.
 *
 * @return struct allocator
 *   The allocator.
 */
struct allocator allocator_counter_functions(struct allocator_counter *counter);

#endif // ALLOCATOR_COUNTER_H
