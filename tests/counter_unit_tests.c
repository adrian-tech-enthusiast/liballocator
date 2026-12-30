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
 * @file counter_unit_tests.c
 * @brief The tests of what the counter counts, and which calls it makes fail.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <test.h>
#include "../include/allocator.h"
#include "../include/allocator_counter.h"
#include "../include/allocator_pool.h"
#include "chosen_allocator.h"
#include "counter_unit_tests.h"

/**
 * The calls that a test of the failures makes.
 */
#define TRY_COUNT 5

/**
 * A function of the counter that says which call has to fail.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param size_t call_number
 *   The number of the call.
 */
typedef void (*failure_function)(struct allocator_counter *counter, size_t call_number);

/**
 * Which call has to fail, and what five calls then give.
 */
struct failure_case {

  /**
   * What is tested.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The function that sets the failure.
   *
   * @var failure_function fail.
   */
  failure_function fail;

  /**
   * The number it gets.
   *
   * @var size_t call_number.
   */
  size_t call_number;

  /**
   * One letter for each call: 'b' for a block, '-' for none.
   *
   * @var const char *expected.
   */
  const char *expected;
};

/**
 * The failures. They run on one counter, one after the other. So each one also
 * has to take the place of the last one.
 */
static const struct failure_case failure_cases[] = {
  {"the next call fails", allocator_counter_fail_once, 1, "-bbbb"},
  {"the third call fails", allocator_counter_fail_once, 3, "bb-bb"},
  {"the fifth call fails", allocator_counter_fail_once, 5, "bbbb-"},
  {"all calls fail", allocator_counter_fail_from, 1, "-----"},
  {"no call fails, after all did", allocator_counter_fail_once, 0, "bbbbb"},
  {"all calls fail from the third on", allocator_counter_fail_from, 3, "bb---"},
  {"no call fails from the number 0 on", allocator_counter_fail_from, 0, "bbbbb"},
  {"the last number there is", allocator_counter_fail_from, SIZE_MAX, "bbbbb"},
  {"the last number there is, once", allocator_counter_fail_once, SIZE_MAX, "bbbbb"},
};

/**
 * Check both counts.
 *
 * @param const struct allocator_counter *counter
 *   The counter.
 * @param size_t block_count
 *   The blocks that have to be in use.
 * @param size_t call_count
 *   The calls that there have to be.
 * @param const char *name
 *   What is checked.
 *
 * @return int
 *   0 when both are right; otherwise 1.
 */
static int check_counts(const struct allocator_counter *counter, size_t block_count, size_t call_count, const char *name) {
  size_t blocks = allocator_counter_blocks(counter);
  size_t calls = allocator_counter_calls(counter);
  return unit_test_report("the counts", blocks == block_count && calls == call_count, name);
}

/**
 * Start counters that are refused: each one lacks one thing.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_start(void) {
  struct allocator_counter counter;
  const struct allocator *plain = plain_allocator();
  struct allocator without_allocate = *plain;
  without_allocate.allocate = NULL;
  struct allocator without_resize = *plain;
  without_resize.resize = NULL;
  struct allocator without_release = *plain;
  without_release.release = NULL;
  int counter_status = allocator_counter_start(NULL, plain);
  int allocate_status = allocator_counter_start(&counter, &without_allocate);
  int resize_status = allocator_counter_start(&counter, &without_resize);
  int free_status = allocator_counter_start(&counter, &without_release);
  int failure_count = unit_test_report("allocator_counter_start()", counter_status == 1, "no counter is refused");
  failure_count += unit_test_report("allocator_counter_start()", allocate_status == 1, "a source that can't allocate is refused");
  failure_count += unit_test_report("allocator_counter_start()", resize_status == 1, "a source that can't resize is refused");
  failure_count += unit_test_report("allocator_counter_start()", free_status == 1, "a source that can't free is refused");
  return failure_count;
}

/**
 * Start counters on their own functions, which would ask themselves without end, and on
 * other functions with the same context: a program may have the counter as the first field
 * of a struct of its own.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_own_functions(void) {
  struct allocator_counter counter;
  struct allocator own_functions = allocator_counter_functions(&counter);
  struct allocator other_functions = *plain_allocator();
  other_functions.context = &counter;
  int own_status = allocator_counter_start(&counter, &own_functions);
  int measuring_status = allocator_counter_start_measuring(&counter, &own_functions);
  int other_status = allocator_counter_start(&counter, &other_functions);
  int failure_count = unit_test_report("allocator_counter_start()", own_status == 1, "the counter itself is refused as its source");
  failure_count += unit_test_report("allocator_counter_start_measuring()", measuring_status == 1, "the counter itself is refused as its source");
  failure_count += unit_test_report("allocator_counter_start()", other_status == 0, "other functions with the counter as their context are taken");
  return failure_count;
}

/**
 * Start a counter on C's own functions, and choose it for the blocks of a test.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 *
 * @return int
 *   0 when the test passed; otherwise 1.
 */
static int choose_new_counter(struct allocator_counter *counter) {
  struct allocator functions;
  int status = start_plain_counter(counter, &functions);
  choose_allocator(&functions);
  if (status != 0) {
    return unit_test_report("allocator_counter_start()", 0, "a whole source is taken");
  }
  return 0;
}

/**
 * Count blocks and calls.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_counts(void) {
  struct allocator_counter counter;
  int failure_count = choose_new_counter(&counter);
  failure_count += check_counts(&counter, 0, 0, "nothing at the start");
  void *first = allocator_allocate(1, 1);
  void *second = allocator_allocate(1, 1);
  failure_count += check_counts(&counter, 2, 2, "two blocks with two calls");
  void *resized = allocator_resize(second, 100, 1);
  failure_count += check_counts(&counter, 2, 3, "a new size is a call, and no new block");
  void *nothing = allocator_allocate(0, 1);
  failure_count += check_counts(&counter, 2, 3, "a size that is refused is no call");
  allocator_free(first);
  failure_count += check_counts(&counter, 1, 3, "one block less, and no call");
  allocator_free(resized);
  allocator_free(nothing); // It is NULL.
  failure_count += check_counts(&counter, 0, 3, "no block, and NULL isn't one");
  choose_allocator(NULL);
  return failure_count;
}

/**
 * Ask for five blocks, and free each one at once.
 *
 * @param char results_out[TRY_COUNT + 1]
 *   Receives one letter for each: 'b' for a block, '-' for none.
 */
static void try_five_blocks(char results_out[TRY_COUNT + 1]) {
  for (int i = 0; i < TRY_COUNT; i++) {
    void *block = allocator_allocate(8, 1);
    results_out[i] = (block != NULL) ? 'b' : '-';
    allocator_free(block);
  }
  results_out[TRY_COUNT] = '\0';
}

/**
 * Make each call of the table fail.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_failures(void) {
  struct allocator_counter counter;
  char results[TRY_COUNT + 1];
  int failure_count = choose_new_counter(&counter);
  for (size_t i = 0; i < sizeof(failure_cases) / sizeof(failure_cases[0]); i++) {
    failure_cases[i].fail(&counter, failure_cases[i].call_number);
    try_five_blocks(results);
    int difference = strcmp(results, failure_cases[i].expected);
    failure_count += unit_test_report("which calls fail", difference == 0, failure_cases[i].name);
  }

  // The last way to end it.
  allocator_counter_fail_from(&counter, 1);
  allocator_counter_fail_none(&counter);
  try_five_blocks(results);
  int difference = strcmp(results, "bbbbb");
  failure_count += unit_test_report("allocator_counter_fail_none()", difference == 0, "no call fails any more");
  choose_allocator(NULL);
  return failure_count;
}

/**
 * Let a new size fail.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_failing_resize(void) {
  struct allocator_counter counter;
  int failure_count = choose_new_counter(&counter);
  char *text = allocator_allocate(4, 1);
  if (text == NULL) {
    choose_allocator(NULL);
    return failure_count + unit_test_report("a new size that fails", 0, "a block to resize");
  }
  memcpy(text, "abc", 4);
  allocator_counter_fail_once(&counter, 1);
  char *resized = allocator_resize(text, 1000, 1);
  char *last_text = (resized != NULL) ? resized : text;
  int difference = strcmp(last_text, "abc");
  failure_count += unit_test_report("a new size that fails", resized == NULL, "the caller gets NULL");
  failure_count += unit_test_report("a new size that fails", difference == 0, "the old block is as it was");
  failure_count += check_counts(&counter, 1, 2, "the call counts, and the block is still in use");
  allocator_free(last_text);
  choose_allocator(NULL);
  return failure_count;
}

/**
 * Allocate three blocks as a program does: when one is missing, free the others
 * and say so.
 *
 * @return int
 *   0 when there were three; otherwise 1.
 */
static int use_three_blocks(void) {
  void *blocks[3] = {NULL, NULL, NULL};
  int status = 0;
  for (int i = 0; i < 3 && status == 0; i++) {
    blocks[i] = allocator_allocate(10, 1);
    if (blocks[i] == NULL) {
      status = 1;
    }
  }
  for (int i = 0; i < 3; i++) {
    allocator_free(blocks[i]);
  }
  return status;
}

/**
 * Let each of three allocations fail in turn.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_each_in_turn(void) {
  static const char *names[] = {"the first of three calls", "the second one", "the third one"};
  struct allocator_counter counter;
  int failure_count = choose_new_counter(&counter);
  for (size_t i = 0; i < 3; i++) {
    allocator_counter_fail_once(&counter, i + 1);
    int once_status = use_three_blocks();
    allocator_counter_fail_from(&counter, i + 1);
    int from_status = use_three_blocks();
    size_t block_count = allocator_counter_blocks(&counter);
    int is_right = once_status == 1 && from_status == 1 && block_count == 0;
    failure_count += unit_test_report("a failure is reported, and no block is left", is_right, names[i]);
  }
  allocator_counter_fail_once(&counter, 4);
  int status = use_three_blocks();
  choose_allocator(NULL);
  failure_count += unit_test_report("no failure", status == 0, "the fourth of three calls");
  return failure_count;
}

/**
 * Use a block of a counter that stands on another one: each call has to reach the source
 * with the source's own context.
 *
 * @param struct allocator_counter *counter
 *   The counter. One call failed before.
 * @param const struct allocator_counter *source
 *   Its source.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_working_source(struct allocator_counter *counter, const struct allocator_counter *source) {
  struct allocator functions = allocator_counter_functions(counter);
  choose_allocator(&functions);
  void *block = allocator_allocate(1, 1);
  void *resized = allocator_resize(block, 2, 1);
  int failure_count = check_counts(source, 1, 3, "the source has the block, after a new size too");
  allocator_free(resized);
  choose_allocator(NULL);
  failure_count += check_counts(source, 0, 3, "the source gets the block back");
  failure_count += check_counts(counter, 0, 3, "and the counter in front has none left");
  return failure_count;
}

/**
 * Put a counter on another one, which has no memory at first, and then has.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_failing_source(void) {
  struct allocator_counter source;
  struct allocator_counter counter;
  struct allocator source_functions;
  int source_status = start_plain_counter(&source, &source_functions);
  int counter_status = allocator_counter_start(&counter, &source_functions);
  if (source_status != 0 || counter_status != 0) {
    return unit_test_report("a source without memory", 0, "both counters start");
  }
  struct allocator functions = allocator_counter_functions(&counter);
  allocator_counter_fail_once(&source, 1);
  const void *missing = functions.allocate(1, functions.context);
  int failure_count = unit_test_report("a source without memory", missing == NULL, "the caller gets NULL");
  failure_count += check_counts(&counter, 0, 1, "a block that isn't there doesn't count");
  failure_count += check_counts(&source, 0, 1, "the source was asked");
  return failure_count + test_working_source(&counter, &source);
}

/**
 * What a job of the rounds does.
 */
struct round_job {

  /**
   * How many blocks it asks for.
   *
   * @var size_t block_count.
   */
  size_t block_count;

  /**
   * How many more it asks for each time.
   *
   * @var size_t growth.
   */
  size_t growth;

  /**
   * The block that it can do without, counted from 1; 0 for none.
   *
   * @var size_t spare_block.
   */
  size_t spare_block;

  /**
   * The block whose failure it reports without freeing the ones before; 0 for none.
   *
   * @var size_t leaking_block.
   */
  size_t leaking_block;

  /**
   * 1 when it says that there was no memory, whatever happens.
   *
   * @var int is_always_failing.
   */
  int is_always_failing;

  /**
   * 1 when its result is wrong once a block was missing.
   *
   * @var int is_wrong_without_memory.
   */
  int is_wrong_without_memory;

  /**
   * 1 when it asks for one more block once one was missing, as for a message, and its result
   * is wrong without this one.
   *
   * @var int is_asking_again.
   */
  int is_asking_again;

  /**
   * How often it ran.
   *
   * @var size_t run_count.
   */
  size_t run_count;

  /**
   * The blocks, which the test frees when the job left some.
   *
   * @var void *blocks[TRY_COUNT].
   */
  void *blocks[TRY_COUNT];
};

/**
 * Free the blocks of a job.
 *
 * @param struct round_job *job
 *   The job.
 */
static void free_round_blocks(struct round_job *job) {
  for (size_t i = 0; i < TRY_COUNT; i++) {
    allocator_free(job->blocks[i]);
    job->blocks[i] = NULL;
  }
}

/**
 * Ask for the blocks of a job, up to the first one that is missing and that it needs.
 *
 * @param struct round_job *job
 *   The job, which has no block.
 * @param size_t block_count
 *   How many blocks it asks for.
 *
 * @return size_t
 *   The number of the block that is missing, counted from 1; 0 for none.
 */
static size_t ask_for_round_blocks(struct round_job *job, size_t block_count) {
  for (size_t i = 0; i < block_count; i++) {
    job->blocks[i] = allocator_allocate(10, 1);
    if (job->blocks[i] == NULL && i + 1 != job->spare_block) {
      return i + 1;
    }
  }
  return 0;
}

/**
 * Ask for one more block after a failure, when the job does that, and free it.
 *
 * @param const struct round_job *job
 *   The job.
 *
 * @return int
 *   0 when the block is missing; otherwise 1.
 */
static int round_job_can_go_on(const struct round_job *job) {
  if (job->is_asking_again == 0) {
    return 1;
  }
  void *message = allocator_allocate(10, 1);
  int is_there = (message != NULL);
  allocator_free(message);
  return is_there;
}

/**
 * Do the job of a test: ask for its blocks, stop at the first one that is missing, and
 * free the others.
 *
 * @param void *context
 *   The struct round_job.
 *
 * @return enum allocator_job_result
 *   What the job says about itself.
 */
static enum allocator_job_result play_round_job(void *context) {
  struct round_job *job = context;
  size_t block_count = job->block_count + (job->growth * job->run_count);
  job->run_count++;
  free_round_blocks(job); // What the round before has left.
  size_t missing_block = ask_for_round_blocks(job, block_count);
  if (missing_block == 0 || missing_block != job->leaking_block) {
    free_round_blocks(job);
  }
  if (missing_block > 0 && (job->is_wrong_without_memory != 0 || !round_job_can_go_on(job))) {
    return ALLOCATOR_JOB_WRONG;
  }
  return (missing_block > 0 || job->is_always_failing != 0) ? ALLOCATOR_JOB_FAILED : ALLOCATOR_JOB_DONE;
}

/**
 * A job, the limit of its rounds, and the reports that it has to give.
 */
struct round_case {

  /**
   * What the job does.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The job.
   *
   * @var struct round_job job.
   */
  struct round_job job;

  /**
   * The most rounds.
   *
   * @var size_t most_rounds.
   */
  size_t most_rounds;

  /**
   * The report when one request fails in each round.
   *
   * @var struct allocator_counter_report expected.
   */
  struct allocator_counter_report expected;

  /**
   * The report when the requests after it fail too.
   *
   * @var struct allocator_counter_report expected_from.
   */
  struct allocator_counter_report expected_from;

  /**
   * How often the job has to run, in both ways.
   *
   * @var size_t run_count.
   */
  size_t run_count;
};

/**
 * The jobs. The reports have the requests that failed, the wrong rounds, and the first of
 * them.
 */
static const struct round_case round_cases[] = {
  {"three blocks", {.block_count = 3}, 100, {3, 0, 0}, {3, 0, 0}, 4},
  {"three blocks, and just enough rounds", {.block_count = 3}, 4, {3, 0, 0}, {3, 0, 0}, 4},
  {"three blocks, and one round too few", {.block_count = 3}, 3, {3, 1, 4}, {3, 1, 4}, 3},
  {"no block: its memory comes from elsewhere", {.block_count = 0}, 100, {0, 1, 1}, {0, 1, 1}, 1},
  {"no round", {.block_count = 3}, 0, {0, 1, 1}, {0, 1, 1}, 0},
  {"it does its work without the second block", {.block_count = 3, .spare_block = 2}, 100, {3, 1, 2}, {3, 0, 0}, 4},
  {"it does its work without the second block, and has one round too few", {.block_count = 3, .spare_block = 2}, 3, {3, 2, 2}, {3, 1, 4}, 3},
  {"it does its work without the last block", {.block_count = 3, .spare_block = 3}, 100, {3, 1, 3}, {3, 1, 3}, 4},
  {"it gives a wrong result without memory", {.block_count = 3, .is_wrong_without_memory = 1}, 100, {3, 3, 1}, {3, 3, 1}, 4},
  {"it asks for memory again after a failure", {.block_count = 3, .is_asking_again = 1}, 100, {3, 0, 0}, {3, 3, 1}, 4},
  {"it fails always", {.block_count = 2, .is_always_failing = 1}, 100, {2, 1, 3}, {2, 1, 3}, 3},
  {"it fails always, and needs no block", {.is_always_failing = 1}, 100, {0, 1, 1}, {0, 1, 1}, 1},
  {"it asks for one block more each time", {.block_count = 1, .growth = 1}, 5, {5, 1, 6}, {5, 1, 6}, 5},
  {"it leaves the first block when the second one is missing", {.block_count = 3, .leaking_block = 2}, 100, {3, 1, 2}, {3, 1, 2}, 4},
};

/**
 * A function that runs a job, and lets its requests fail in turn.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param allocator_job_function job
 *   The job.
 * @param void *context
 *   Handed to it as it is.
 * @param size_t most_rounds
 *   The most rounds.
 *
 * @return struct allocator_counter_report
 *   What it has seen.
 */
typedef struct allocator_counter_report (*run_function)(struct allocator_counter *counter, allocator_job_function job, void *context, size_t most_rounds);

/**
 * One of the two ways to let the requests of a job fail in turn.
 */
struct run_way {

  /**
   * The name of the function.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The name of the check of the rounds.
   *
   * @var const char *rounds_name.
   */
  const char *rounds_name;

  /**
   * The name of the check of what comes afterwards.
   *
   * @var const char *afterwards_name.
   */
  const char *afterwards_name;

  /**
   * The function.
   *
   * @var run_function run.
   */
  run_function run;

  /**
   * 1 when the requests after the failing one fail too.
   *
   * @var int is_failing_on.
   */
  int is_failing_on;
};

/**
 * The two ways.
 */
static const struct run_way run_ways[] = {
  {"allocator_counter_fail_each()", "the number of rounds", "no request fails afterwards", allocator_counter_fail_each, 0},
  {"allocator_counter_fail_from_each()", "the number of rounds, when all later requests fail too", "no request fails after such a run", allocator_counter_fail_from_each, 1},
};

/**
 * Compare a report with the one that a job has to give.
 *
 * @param const struct allocator_counter_report *report
 *   The report.
 * @param const struct allocator_counter_report *expected
 *   The right one.
 *
 * @return int
 *   1 when they are the same; otherwise 0.
 */
static int is_same_report(const struct allocator_counter_report *report, const struct allocator_counter_report *expected) {
  return report->failed_count == expected->failed_count && report->wrong_count == expected->wrong_count && report->first_wrong == expected->first_wrong;
}

/**
 * Let each request of one job fail in turn.
 *
 * @param struct allocator_counter *counter
 *   The counter, which is chosen and has no block.
 * @param const struct run_way *way
 *   The way to do it.
 * @param const struct round_case *test
 *   The job and its reports.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_round_case(struct allocator_counter *counter, const struct run_way *way, const struct round_case *test) {
  struct round_job job = test->job;
  const struct allocator_counter_report *expected = (way->is_failing_on != 0) ? &test->expected_from : &test->expected;

  // A failure that was set before has no part in it, and none stays afterwards.
  allocator_counter_fail_from(counter, 2);
  struct allocator_counter_report report = way->run(counter, play_round_job, &job, test->most_rounds);
  void *block = allocator_allocate(1, 1);
  int is_right = is_same_report(&report, expected);
  int failure_count = unit_test_report(way->name, is_right, test->name);
  failure_count += unit_test_report(way->rounds_name, job.run_count == test->run_count, test->name);
  failure_count += unit_test_report(way->afterwards_name, block != NULL, test->name);
  allocator_free(block);
  free_round_blocks(&job);
  return failure_count;
}

/**
 * Let each request of the jobs fail in turn, and ask for rounds that can't be.
 *
 * @param const struct run_way *way
 *   The way to do it.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_rounds(const struct run_way *way) {
  struct allocator_counter counter;
  int failure_count = choose_new_counter(&counter);
  for (size_t i = 0; i < sizeof(round_cases) / sizeof(round_cases[0]); i++) {
    failure_count += test_round_case(&counter, way, &round_cases[i]);
  }
  struct round_job job = {.block_count = 1};
  struct allocator_counter_report without_counter = way->run(NULL, play_round_job, &job, 100);
  struct allocator_counter_report without_job = way->run(&counter, NULL, &job, 100);
  choose_allocator(NULL);
  failure_count += unit_test_report(way->name, without_counter.wrong_count == 1 && job.run_count == 0, "no counter is wrong");
  failure_count += unit_test_report(way->name, without_job.wrong_count == 1, "no job is wrong");
  return failure_count;
}

/**
 * A job that runs in both ways, and what comes out.
 */
struct ways_case {

  /**
   * What the job does.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The job.
   *
   * @var struct round_job job.
   */
  struct round_job job;

  /**
   * How often it has to ask for memory; 0 when the test doesn't know.
   *
   * @var size_t request_count.
   */
  size_t request_count;

  /**
   * The most rounds.
   *
   * @var size_t most_rounds.
   */
  size_t most_rounds;

  /**
   * 1 when both ways are right; otherwise 0.
   *
   * @var int is_right.
   */
  int is_right;

  /**
   * The whole text.
   *
   * @var const char *text.
   */
  const char *text;
};

/**
 * The jobs in both ways. The limit of the rounds is 0 or too small beside a known number,
 * because it isn't read then. The growth of the last job takes one block away each time, so the
 * first way sees 5, 4, 3 and 2 of them, and the second one only 1 and 0.
 */
static const struct ways_case ways_cases[] = {
  {"both ways: three blocks", {.block_count = 3}, 3, 0, 1, "requests for memory that fail, alone and with all after them: 3"},
  {"both ways: three blocks, with a limit that isn't read", {.block_count = 3}, 3, 1, 1, "requests for memory that fail, alone and with all after them: 3"},
  {"both ways: a number that isn't known", {.block_count = 3}, 0, 100, 1, "requests for memory that fail, alone and with all after them: 3"},
  {"both ways: a number that isn't known, and just enough rounds", {.block_count = 3}, 0, 4, 1, "requests for memory that fail, alone and with all after them: 3"},
  {"both ways: a number that isn't known, and one round too few", {.block_count = 3}, 0, 3, 0, "requests for memory that fail alone: 3; wrong rounds: 1, the first is round 4. With all after them: 3; wrong rounds: 1, the first is round 4"},
  {"both ways: neither the number nor the limit", {.block_count = 3}, 0, 0, 0, "requests for memory that fail alone: 0; wrong rounds: 1, the first is round 1. With all after them: 0; wrong rounds: 1, the first is round 1"},
  {"both ways: it asks for one block less than it has to", {.block_count = 3}, 4, 0, 0, "requests for memory that fail alone: 3 instead of 4. With all after them: 3 instead of 4"},
  {"both ways: it asks for one block more than it has to", {.block_count = 3}, 2, 0, 0, "requests for memory that fail alone: 3 instead of 2; wrong rounds: 1, the first is round 4. With all after them: 3 instead of 2; wrong rounds: 1, the first is round 4"},
  {"both ways: it does its work without the second block", {.block_count = 3, .spare_block = 2}, 3, 0, 0, "requests for memory that fail alone: 3; wrong rounds: 1, the first is round 2. With all after them: 3"},
  {"both ways: it asks for memory again after a failure", {.block_count = 3, .is_asking_again = 1}, 3, 0, 0, "requests for memory that fail alone: 3. With all after them: 3; wrong rounds: 3, the first is round 1"},
  {"both ways: it asks for nothing", {.block_count = 0}, 1, 0, 0, "requests for memory that fail alone: 0 instead of 1; wrong rounds: 1, the first is round 1. With all after them: 0 instead of 1; wrong rounds: 1, the first is round 1"},
  {"both ways: it asks for nothing, and the number isn't known", {.block_count = 0}, 0, 100, 0, "requests for memory that fail alone: 0; wrong rounds: 1, the first is round 1. With all after them: 0; wrong rounds: 1, the first is round 1"},
  {"both ways: it asks for one block less each time", {.block_count = 5, .growth = SIZE_MAX}, 0, 100, 0, "requests for memory that fail alone: 3. With all after them: 1 instead of 3"},
};

/**
 * Run each job in both ways, and read its text.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_both_ways(void) {
  struct allocator_counter counter;
  int failure_count = choose_new_counter(&counter);
  for (size_t i = 0; i < sizeof(ways_cases) / sizeof(ways_cases[0]); i++) {
    const struct ways_case *test = &ways_cases[i];
    struct round_job round_job = test->job;
    const struct allocator_counter_job job = {.run = play_round_job, .context = &round_job, .request_count = test->request_count, .most_rounds = test->most_rounds};
    char text[ALLOCATOR_COUNTER_TEXT_SIZE];
    int is_right = allocator_counter_fail_both_ways(&counter, &job, text, sizeof(text));
    failure_count += unit_test_report("allocator_counter_fail_both_ways()", is_right == test->is_right, test->name);
    failure_count += unit_test_text(test->name, text, test->text);
  }

  // One round more than the largest number is none. The limit has to stay at this number then.
  struct round_job one_block = {.block_count = 1};
  const struct allocator_counter_job job = {.run = play_round_job, .context = &one_block, .request_count = SIZE_MAX};
  char text[ALLOCATOR_COUNTER_TEXT_SIZE];
  char expected[ALLOCATOR_COUNTER_TEXT_SIZE];
  (void)snprintf(expected, sizeof(expected), "requests for memory that fail alone: 1 instead of %zu. With all after them: 1 instead of %zu", SIZE_MAX, SIZE_MAX); // It fits.
  int is_right = allocator_counter_fail_both_ways(&counter, &job, text, sizeof(text));
  failure_count += unit_test_report("allocator_counter_fail_both_ways()", is_right == 0, "the largest number");
  failure_count += unit_test_text("both ways: the largest number", text, expected);
  choose_allocator(NULL);
  return failure_count;
}

/**
 * Leave out what a run in both ways needs. The text says what is missing, and nothing runs.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_missing_parts(void) {
  struct allocator_counter counter;
  int failure_count = choose_new_counter(&counter);
  struct round_job round_job = {.block_count = 1};
  const struct allocator_counter_job job = {.run = play_round_job, .context = &round_job, .request_count = 1};
  const struct allocator_counter_job without_function = {.context = &round_job, .request_count = 1};
  char text[ALLOCATOR_COUNTER_TEXT_SIZE];
  int is_right = allocator_counter_fail_both_ways(NULL, &job, text, sizeof(text));
  failure_count += unit_test_report("allocator_counter_fail_both_ways()", is_right == 0, "no counter is wrong");
  failure_count += unit_test_text("both ways without a counter", text, "there is no counter");
  is_right = allocator_counter_fail_both_ways(&counter, NULL, text, sizeof(text));
  failure_count += unit_test_report("allocator_counter_fail_both_ways()", is_right == 0, "no job is wrong");
  failure_count += unit_test_text("both ways without a job", text, "there is no job");
  is_right = allocator_counter_fail_both_ways(&counter, &without_function, text, sizeof(text));
  failure_count += unit_test_report("allocator_counter_fail_both_ways()", is_right == 0, "a job without its function is wrong");
  failure_count += unit_test_text("both ways without the function of the job", text, "the job has no function");

  int without_text = allocator_counter_fail_both_ways(&counter, &job, NULL, sizeof(text));
  int without_room = allocator_counter_fail_both_ways(&counter, &job, text, 0);
  failure_count += unit_test_report("allocator_counter_fail_both_ways()", without_text == 0 && without_room == 0, "no text and no room are wrong");
  failure_count += unit_test_text("both ways without room for the text", text, "the job has no function");
  failure_count += unit_test_report("allocator_counter_fail_both_ways()", round_job.run_count == 0, "nothing runs when something is missing");
  choose_allocator(NULL);
  return failure_count;
}

/**
 * A room that is too small for the words, and what stands there then.
 */
struct room_case {

  /**
   * The name of the test.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The bytes of the room.
   *
   * @var size_t size.
   */
  size_t size;

  /**
   * The text of a run.
   *
   * @var const char *text.
   */
  const char *text;

  /**
   * The text without a counter.
   *
   * @var const char *missing_text.
   */
  const char *missing_text;
};

/**
 * The small rooms.
 */
static const struct room_case room_cases[] = {
  {"both ways: room for the closing zero byte alone", 1, "", ""},
  {"both ways: room for nine letters", 10, "requests ", "there is "},
};

/**
 * Run a job in both ways with too little room. The answer stays right, and the byte behind the
 * room isn't touched.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_small_rooms(void) {
  struct allocator_counter counter;
  int failure_count = choose_new_counter(&counter);
  struct round_job round_job = {.block_count = 2};
  const struct allocator_counter_job job = {.run = play_round_job, .context = &round_job, .request_count = 2};
  for (size_t i = 0; i < sizeof(room_cases) / sizeof(room_cases[0]); i++) {
    const struct room_case *test = &room_cases[i];
    char text[ALLOCATOR_COUNTER_TEXT_SIZE];
    unit_test_mark_values(text, sizeof(text), 1);
    int is_right = allocator_counter_fail_both_ways(&counter, &job, text, test->size);
    failure_count += unit_test_report("allocator_counter_fail_both_ways()", is_right != 0, test->name);
    failure_count += unit_test_text(test->name, text, test->text);
    int is_missing_right = allocator_counter_fail_both_ways(NULL, &job, text, test->size);
    int difference = strcmp(text, test->missing_text);
    failure_count += unit_test_report("the words for a missing counter", is_missing_right == 0 && difference == 0, test->name);
    size_t change_count = unit_test_count_changes(&text[test->size], sizeof(text) - test->size, 1);
    failure_count += unit_test_report("the bytes behind the room", change_count == 0, test->name);
  }
  choose_allocator(NULL);
  return failure_count;
}

/**
 * Ask for two blocks. When the second one is missing, keep the first one for good.
 *
 * @param void *context
 *   The void* that gets the block that is kept.
 *
 * @return enum allocator_job_result
 *   What the job says about itself.
 */
static enum allocator_job_result keep_first_block(void *context) {
  void **kept_block = context;
  void *first = allocator_allocate(1, 1);
  if (first == NULL) {
    return ALLOCATOR_JOB_FAILED;
  }
  void *second = allocator_allocate(1, 1);
  if (second == NULL) {
    *kept_block = first;
    return ALLOCATOR_JOB_FAILED;
  }
  allocator_free(second);
  allocator_free(first);
  return ALLOCATOR_JOB_DONE;
}

/**
 * Run the job above. Its block is still there in the round after, and that one is right.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_kept_block(void) {
  struct allocator_counter counter;
  int failure_count = choose_new_counter(&counter);
  void *kept_block = NULL;
  const struct allocator_counter_report expected = {2, 1, 2};
  struct allocator_counter_report report = allocator_counter_fail_each(&counter, keep_first_block, &kept_block, 100);
  int is_right = is_same_report(&report, &expected);
  allocator_free(kept_block);
  choose_allocator(NULL);
  return failure_count + unit_test_report("allocator_counter_fail_each()", is_right, "a block that is kept makes one round wrong, and not the next one");
}

/**
 * How many blocks the pool below has, and their size in bytes.
 */
#define POOL_BLOCK_COUNT 10
#define POOL_BLOCK_SIZE 16

/**
 * Ask for a block, and free it twice.
 *
 * @param void *context
 *   The struct allocator that gives it.
 *
 * @return enum allocator_job_result
 *   What the job says about itself: nothing of its mistake.
 */
static enum allocator_job_result free_block_twice(void *context) {
  const struct allocator *functions = context;
  void *block = functions->allocate(1, functions->context);
  if (block == NULL) {
    return ALLOCATOR_JOB_FAILED;
  }
  functions->release(block, functions->context);
  functions->release(block, functions->context);
  return ALLOCATOR_JOB_DONE;
}

/**
 * Run the job above, while other blocks are in use. They come from a pool, where a second
 * free does no harm.
 *
 * @param size_t block_count
 *   The number of other blocks.
 * @param const char *name
 *   The name of the test.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_freed_twice(size_t block_count, const char *name) {
  _Alignas(16) unsigned char memory[POOL_BLOCK_COUNT * POOL_BLOCK_SIZE];
  struct allocator_pool pool;
  int start_failures = allocator_pool_start(&pool, memory, sizeof(memory), POOL_BLOCK_SIZE);
  struct allocator pool_functions = allocator_pool_functions(&pool);
  struct allocator_counter counter;
  start_failures += allocator_counter_start(&counter, &pool_functions);
  if (start_failures > 0) {
    return unit_test_report("allocator_counter_fail_each()", 0, name);
  }
  struct allocator functions = allocator_counter_functions(&counter);
  size_t given_count = 0;
  for (size_t i = 0; i < block_count; i++) {
    const void *block = functions.allocate(1, functions.context);
    given_count += (block == NULL) ? 0 : 1;
  }
  const struct allocator_counter_report expected = {1, 1, 2};
  struct allocator_counter_report report = allocator_counter_fail_each(&counter, free_block_twice, &functions, 100);
  int is_right = given_count == block_count && is_same_report(&report, &expected);
  return unit_test_report("allocator_counter_fail_each()", is_right, name);
}

/**
 * Free the block of a test in a group of libtest.
 *
 * @return int
 *   EXIT_SUCCESS when there was a block; otherwise EXIT_FAILURE.
 */
static int run_group_with_block(void) {
  void *block = allocator_allocate(1, 1);
  int is_there = (block != NULL);
  allocator_free(block);
  return (is_there != 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}

/**
 * Give the counter to libtest, which asks it for the blocks before and after each group.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_blocks_of_context(void) {
  struct allocator_counter counter;
  int failure_count = choose_new_counter(&counter);
  void *earlier_block = allocator_allocate(1, 1);
  size_t block_count = allocator_counter_blocks_of_context(&counter);
  const struct unit_test_group group = {"a group that a counter watches", run_group_with_block};
  int status = unit_test_run_groups(&group, 1, allocator_counter_blocks_of_context, &counter);
  failure_count += unit_test_report("allocator_counter_blocks_of_context()", block_count == 1, "it gives the blocks in use");
  failure_count += unit_test_report("allocator_counter_blocks_of_context()", status == EXIT_SUCCESS, "libtest takes it for its groups");
  allocator_free(earlier_block);
  choose_allocator(NULL);
  return failure_count;
}

/** {@inheritdoc} */
int run_counter_unit_tests(void) {
  int failure_count = test_start();
  failure_count += test_own_functions();
  failure_count += test_failing_source();
  failure_count += test_counts();
  failure_count += test_blocks_of_context();
  failure_count += test_failures();
  failure_count += test_each_in_turn();
  failure_count += test_rounds(&run_ways[0]);
  failure_count += test_rounds(&run_ways[1]);
  failure_count += test_both_ways();
  failure_count += test_missing_parts();
  failure_count += test_small_rooms();
  failure_count += test_kept_block();
  failure_count += test_freed_twice(0, "it notices a block that is freed twice");
  failure_count += test_freed_twice(5, "it notices that when other blocks are in use too");
  failure_count += test_failing_resize();
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
