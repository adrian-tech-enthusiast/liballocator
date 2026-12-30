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
 * @brief An allocator that counts, makes a chosen call fail, and sets limits.
 *
 * It stands before another allocator, its source, and hands each call on. So a
 * test sees whether a block is left, and what a program does when there is no
 * memory. A block is the source's own: nothing is added, and Valgrind sees which
 * bytes nobody set.
 *
 * A counter that measures also knows the bytes in use, and the most at any time.
 * It keeps the size of each block in a table beside the blocks, so it needs some
 * memory of its source, and takes a little longer for each call.
 *
 * - **The numbers are those of the requests.** What the source needs for itself isn't
 *   in them: the bytes that malloc() puts before a block, or the old block beside
 *   the new one while a new size moves it. The table isn't in them either.
 * - **The limits** are for a finished program too, not only for its tests: it can
 *   refuse a request cleanly before the system has no memory left.
 *
 * What NULL and SIZE_MAX mean stands in allocator_type.h, for all headers.
 *
 * The counts, the bytes and the limits are right with several threads. A test that
 * makes a chosen call fail runs on one thread, or another call would be the n-th each
 * time.
 *
 * Each call costs some nanoseconds more than without the counter. All threads change
 * the same counts, so they wait for each other when they allocate many small blocks
 * at the same time: two threads can then take longer than one. A program that
 * allocates once for each task, and not for each item, doesn't notice it.
 */

#ifndef ALLOCATOR_COUNTER_H
#define ALLOCATOR_COUNTER_H

#include <stdatomic.h>
#include <stddef.h>
#include "allocator_block_table.h"
#include "allocator_type.h"

/**
 * A counter. The program declares one, and it has to stay as long as the program
 * uses memory. Its fields are for the library only.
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
   * 1 when the counter knows the size of each block; otherwise 0, and the fields
   * below stay as they are.
   *
   * @var int is_measuring.
   */
  int is_measuring;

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
 * What allocator_counter_fail_each() or allocator_counter_fail_from_each() has seen.
 */
struct allocator_counter_report {

  /**
   * How many requests failed, each one in a round of its own.
   *
   * @var size_t failed_count.
   */
  size_t failed_count;

  /**
   * How many rounds ended in the wrong way. 0 is what a test wants.
   *
   * @var size_t wrong_count.
   */
  size_t wrong_count;

  /**
   * The first of these rounds, or 0. In round n, the job's n-th request fails, so
   * allocator_counter_fail_once() with this number brings it back, and after a run of
   * allocator_counter_fail_from_each() it is allocator_counter_fail_from().
   *
   * @var size_t first_wrong.
   */
  size_t first_wrong;
};

/**
 * Start a counter, with nothing counted and no call that fails.
 *
 * Start it once. After a second start it knows none of its blocks any more: the memory of
 * its table is lost, and its numbers are wrong.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param const struct allocator *source
 *   Where the blocks come from, which is copied and was started before. NULL stands for
 *   malloc(). The counter's own functions are refused: it would ask itself without end.
 *   So would two allocators that get each other's functions, and that isn't noticed.
 *
 * @return int
 *   0 when it is started. 1 when the counter is NULL, when the source lacks a function or
 *   is the counter itself, or when it is NULL in a build without malloc().
 */
int allocator_counter_start(struct allocator_counter *counter, const struct allocator *source);

/**
 * Start a counter in front of malloc(), and set it as the allocator of the program. It
 * is the first thing that a test does, because allocator_set() has to come before the
 * first block.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 *
 * @return int
 *   0 when every block of the program goes through the counter from now on. 1 when the
 *   counter is NULL, when allocator_set() refuses it, because an allocator is set or a
 *   block was asked for already, or in a build without malloc().
 */
int allocator_counter_install(struct allocator_counter *counter);

/**
 * Give the counter of the program: the same one in each file, for a program that counts all of
 * its blocks. So a test program needs no counter of its own:
 *
 *   struct allocator_counter *counter = allocator_counter_of_program();
 *   if (allocator_counter_install(counter) != 0) {
 *     return EXIT_FAILURE;
 *   }
 *
 * @return struct allocator_counter*
 *   The counter, which stays as long as the program. It counts nothing before it is installed or
 *   started.
 */
struct allocator_counter* allocator_counter_of_program(void);

/**
 * Start a counter as allocator_counter_start() does, once too, and let it know the size
 * of each block. A block that it didn't give itself isn't measured.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param const struct allocator *source
 *   Where the blocks come from, as for allocator_counter_start().
 *
 * @return int
 *   0 when it is started; 1 in the cases of allocator_counter_start().
 */
int allocator_counter_start_measuring(struct allocator_counter *counter, const struct allocator *source);

/**
 * Give what allocator_set() needs to put a counter in place.
 *
 * @param struct allocator_counter *counter
 *   The counter, which was started.
 *
 * @return struct allocator
 *   The allocator.
 */
struct allocator allocator_counter_functions(struct allocator_counter *counter);

/**
 * Give the number of blocks in use. At the end of a program, it is what was
 * never freed.
 *
 * A number near SIZE_MAX means that more blocks were freed than given: one was freed
 * twice, or came from elsewhere. SIZE_MAX itself is one block too many, two are
 * SIZE_MAX - 1, and so on.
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
 * Give the number of calls that asked for memory: for a new block or for another
 * size, also when they failed. A call that the library refuses for its size
 * never arrives here.
 *
 * @param const struct allocator_counter *counter
 *   The counter.
 *
 * @return size_t
 *   The number of calls.
 */
size_t allocator_counter_calls(const struct allocator_counter *counter);

/**
 * Give the number of bytes in use, as the program asked for them.
 *
 * @param const struct allocator_counter *counter
 *   The counter.
 *
 * @return size_t
 *   The number of bytes; SIZE_MAX when the counter doesn't measure.
 */
size_t allocator_counter_bytes(const struct allocator_counter *counter);

/**
 * Give the peak: the most bytes that were in use at the same time since the start.
 * A program that does the same again works with this number as its limit.
 *
 * @param const struct allocator_counter *counter
 *   The counter.
 *
 * @return size_t
 *   The number of bytes; SIZE_MAX when the counter doesn't measure.
 */
size_t allocator_counter_peak(const struct allocator_counter *counter);

/**
 * Let a request fail from now on when it would take the bytes in use above a limit,
 * as on a machine with that much memory. A block that gets smaller is never refused
 * for it, also when more is in use already.
 *
 * @param struct allocator_counter *counter
 *   The counter, which measures.
 * @param size_t size
 *   The limit in bytes. SIZE_MAX is no limit.
 *
 * @return int
 *   0 when the limit is set. 1 when the counter doesn't measure, and then nothing
 *   changes.
 */
int allocator_counter_limit_total(struct allocator_counter *counter, size_t size);

/**
 * Let a request for a larger block fail from now on, and give the smaller ones. So a
 * test sees what a program does when there is enough memory, but only in small
 * pieces. A block that gets smaller is refused too, when its new size is above the
 * limit. A counter that doesn't measure can do this as well.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param size_t size
 *   The size of the largest block that is given, in bytes. SIZE_MAX is no limit.
 */
void allocator_counter_limit_block(struct allocator_counter *counter, size_t size);

/**
 * Make one later call fail, as if there were no memory left. It takes the place
 * of what was to fail before.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param size_t call_number
 *   Which one, counted from now on: 1 is the next call. With 0, no call fails.
 */
void allocator_counter_fail_once(struct allocator_counter *counter, size_t call_number);

/**
 * Make a later call fail, and all calls after it. It takes the place of what was
 * to fail before.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param size_t call_number
 *   The first one, counted from now on: 1 is the next call. With 0, no call
 *   fails.
 */
void allocator_counter_fail_from(struct allocator_counter *counter, size_t call_number);

/**
 * Run a job again and again, and let each of its requests for memory fail in turn: the
 * first one in round 1, the second one in round 2, and so on. In the last round, the
 * job asks for less often than that, so it has all its memory. This ends also when the
 * job never succeeds.
 *
 * A round is wrong
 * - when a request failed, and the job gives something else than ALLOCATOR_JOB_FAILED;
 * - when none failed, and the job gives something else than ALLOCATOR_JOB_DONE;
 * - when a block is left that wasn't there before the round;
 * - when fewer blocks are in use than before the run: the job freed one twice;
 * - when it is the first one, and the job asks this counter for nothing: then its memory
 *   comes from elsewhere, and nothing was tested.
 *
 * Afterwards no call fails because of its number any more, also when one was to fail
 * before. The limits stay. They have to leave the job room to succeed: a limit that it
 * reaches refuses a request in the last round too, where none is chosen to fail, and this
 * round is wrong then, although the job reports the failure as it should. The job may use
 * several threads, but no other thread may use the counter during the run.
 * allocator_stress_run() tries more ways to fail, and takes longer.
 *
 * @param struct allocator_counter *counter
 *   The counter, from which the job gets its memory.
 * @param allocator_job_function job
 *   The job.
 * @param void *context
 *   Handed to it as it is.
 * @param size_t most_rounds
 *   The most rounds, above the number of requests that the job makes. It ends a job that
 *   asks more often each time. A run that needs more has one wrong round more, because
 *   the job never had all its memory.
 *
 * @return struct allocator_counter_report
 *   What it has seen. Without a counter or a job nothing runs, and `wrong_count` is 1.
 */
struct allocator_counter_report allocator_counter_fail_each(struct allocator_counter *counter, allocator_job_function job, void *context, size_t most_rounds);

/**
 * Run a job again and again as allocator_counter_fail_each() does, but let all requests after
 * the failing one fail too: all of them in round 1, all but the first one in round 2, and so on.
 *
 * So the memory stays away once it is missing, as in a program that has used it up. A job that
 * asks for memory again while it cleans up, or while it writes its message, shows its mistake
 * only here. allocator_counter_fail_each() finds the other one: a job that goes on after a
 * failure, because its next request is granted.
 *
 * @param struct allocator_counter *counter
 *   The counter, from which the job gets its memory.
 * @param allocator_job_function job
 *   The job.
 * @param void *context
 *   Handed to it as it is.
 * @param size_t most_rounds
 *   The most rounds, as for allocator_counter_fail_each().
 *
 * @return struct allocator_counter_report
 *   What it has seen, by the rules of allocator_counter_fail_each(). For the same job,
 *   `failed_count` is the same number: how often the job asks when it has all its memory.
 */
struct allocator_counter_report allocator_counter_fail_from_each(struct allocator_counter *counter, allocator_job_function job, void *context, size_t most_rounds);

/**
 * Room for any text of allocator_counter_describe() and of allocator_counter_fail_both_ways(),
 * with its closing zero byte.
 */
#define ALLOCATOR_COUNTER_TEXT_SIZE 320

/**
 * Tell whether a report is what a test expects, and put it into words for the line of the test:
 * "requests for memory that fail in turn: 3". When something is wrong, more follows:
 * " instead of 4" for another number, and "; wrong rounds: 1, the first is round 2".
 *
 *   struct allocator_counter_report report = allocator_counter_fail_each(counter, job, NULL, 100);
 *   char text[ALLOCATOR_COUNTER_TEXT_SIZE];
 *   int is_right = allocator_counter_describe(&report, 3, text, sizeof(text));
 *   failure_count += unit_test_report("json_decode()", is_right, text);
 *
 * @param const struct allocator_counter_report *report
 *   What allocator_counter_fail_each() or allocator_counter_fail_from_each() has given.
 * @param size_t request_count
 *   How often the job has to ask for memory, 1 or more. A test that doesn't care gives the
 *   `failed_count` of the report.
 * @param char *text
 *   Receives the words. They are cut when there is less room than ALLOCATOR_COUNTER_TEXT_SIZE.
 * @param size_t size
 *   The number of bytes at text.
 *
 * @return int
 *   1 when the job asked so often, and no round was wrong. Otherwise 0, also when a pointer is
 *   NULL or the size is 0; nothing is written then.
 */
int allocator_counter_describe(const struct allocator_counter_report *report, size_t request_count, char *text, size_t size);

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
   * number, because it changes with the libraries below the job. The first way finds it out
   * then, and the second one has to come to the same.
   *
   * @var size_t request_count.
   */
  size_t request_count;

  /**
   * The most rounds of each way when request_count is 0, so that a job that never gets done has
   * an end. It has to be larger than the number of requests. With a known number it isn't read:
   * one round more than that is enough.
   *
   * @var size_t most_rounds.
   */
  size_t most_rounds;
};

/**
 * Run a job without memory in both ways, and put into words what has come out, for the line of
 * the test: first each request fails alone, as in allocator_counter_fail_each(), and then each
 * one fails with all after it, as in allocator_counter_fail_from_each().
 *
 *   const struct allocator_counter_job job = {.run = decode_list, .request_count = 3};
 *   char text[ALLOCATOR_COUNTER_TEXT_SIZE];
 *   int is_right = allocator_counter_fail_both_ways(counter, &job, text, sizeof(text));
 *   failure_count += unit_test_report("json_decode()", is_right, text);
 *
 * When all is right, the text is "requests for memory that fail, alone and with all after them:
 * 3". Otherwise it tells about both ways, because a mistake often shows in one of them only:
 * "requests for memory that fail alone: 3; wrong rounds: 1, the first is round 2. With all after
 * them: 3". allocator_counter_fail_once() with the number of a round brings it back in the first
 * way, and allocator_counter_fail_from() in the second one.
 *
 * A test that has something to do between the two ways, such as emptying a log, calls the two
 * functions itself.
 *
 * @param struct allocator_counter *counter
 *   The counter, from which the job gets its memory.
 * @param const struct allocator_counter_job *job
 *   The job.
 * @param char *text
 *   Receives the words. They are cut when there is less room than ALLOCATOR_COUNTER_TEXT_SIZE.
 * @param size_t size
 *   The number of bytes at text.
 *
 * @return int
 *   1 when no round of both ways was wrong, and the job asked as often as it has to. Otherwise
 *   0, also for a job that asks for no memory at all. Without a counter, a job or its function
 *   nothing runs, and the text says what is missing. When the text is NULL or the size is 0,
 *   nothing runs either, and nothing is written.
 */
int allocator_counter_fail_both_ways(struct allocator_counter *counter, const struct allocator_counter_job *job, char *text, size_t size);

/**
 * Make no call fail because of its number any more. The limits stay.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 */
void allocator_counter_fail_none(struct allocator_counter *counter);

#endif // ALLOCATOR_COUNTER_H
