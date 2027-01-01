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
 * @file allocator_counter_failures.c
 * @brief Choose the requests that fail, and run a job once for each of its requests. The counter
 *   that refuses them is in allocator_counter.c.
 */

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include "../include/allocator_counter_failures.h"
#include "../include/allocator_size.h"
#include "allocator_counter_started.h"

/**
 * Give the number of a call that comes later.
 *
 * @param const struct allocator_counter *counter
 *   The counter.
 * @param size_t call_number
 *   Its number, counted from now on.
 *
 * @return size_t
 *   Its number since the start of the counter. SIZE_MAX, which no program reaches, when
 *   that doesn't fit, and for 0: no call has this number.
 */
static size_t counter_later_call(const struct allocator_counter *counter, size_t call_number) {
  if (call_number == 0) {
    return SIZE_MAX;
  }
  size_t call_count = atomic_load(&counter->call_count);
  return allocator_size_add(call_count, call_number);
}

/** {@inheritdoc} */
void allocator_counter_fail_once(struct allocator_counter *counter, size_t call_number) {
  if (!allocator_internal_is_started_counter(counter)) {
    return;
  }
  size_t call = counter_later_call(counter, call_number);
  atomic_store(&counter->first_failure, call);
  atomic_store(&counter->last_failure, call);
}

/** {@inheritdoc} */
void allocator_counter_fail_from(struct allocator_counter *counter, size_t call_number) {
  if (!allocator_internal_is_started_counter(counter)) {
    return;
  }
  size_t first_call = counter_later_call(counter, call_number);
  atomic_store(&counter->first_failure, first_call);
  atomic_store(&counter->last_failure, SIZE_MAX);
}

/** {@inheritdoc} */
void allocator_counter_fail_none(struct allocator_counter *counter) {
  if (!allocator_internal_is_started_counter(counter)) {
    return;
  }
  atomic_store(&counter->last_failure, 0);
}

/**
 * Let a later request fail: allocator_counter_fail_once() or allocator_counter_fail_from().
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param size_t call_number
 *   Which request, counted from now on.
 */
typedef void (*counter_fail_function)(struct allocator_counter *counter, size_t call_number);

/**
 * What each round of a run needs.
 */
struct counter_run {

  /**
   * The counter.
   *
   * @var struct allocator_counter *counter.
   */
  struct allocator_counter *counter;

  /**
   * The job.
   *
   * @var allocator_job_function job.
   */
  allocator_job_function job;

  /**
   * What the job gets.
   *
   * @var void *context.
   */
  void *context;

  /**
   * Lets the request of a round fail.
   *
   * @var counter_fail_function fail_request.
   */
  counter_fail_function fail_request;

  /**
   * How many blocks were in use before the first round.
   *
   * @var size_t first_block_count.
   */
  size_t first_block_count;
};

/**
 * What one round of a run has shown.
 */
struct counter_round {

  /**
   * True when the job made the request that had to fail; false when it made fewer.
   *
   * @var bool has_failed.
   */
  bool has_failed;

  /**
   * True when the job said so, and freed all its blocks.
   *
   * @var bool is_right.
   */
  bool is_right;
};

/**
 * Tell whether the blocks in use are right after a round.
 *
 * @param const struct counter_run *run
 *   The run.
 * @param size_t blocks_before
 *   How many there were before the round.
 *
 * @return bool
 *   True when they are; false when the job left a block, or freed one twice.
 */
static bool run_has_right_blocks(const struct counter_run *run, size_t blocks_before) {
  size_t block_count = allocator_counter_blocks(run->counter);

  // A round may free what an earlier one has left, but nothing from before the run.
  return block_count <= blocks_before && block_count >= run->first_block_count;
}

/**
 * Run a job once, while one of its requests fails.
 *
 * @param const struct counter_run *run
 *   The run.
 * @param size_t request
 *   The number of the request, from 1.
 *
 * @return struct counter_round
 *   What the round has shown.
 */
static struct counter_round run_play_round(const struct counter_run *run, size_t request) {
  size_t calls_before = allocator_counter_calls(run->counter);
  size_t blocks_before = allocator_counter_blocks(run->counter);
  run->fail_request(run->counter, request);
  enum allocator_job_result result = run->job(run->context);
  size_t call_count = allocator_counter_calls(run->counter) - calls_before;

  bool has_failed = (call_count >= request);
  enum allocator_job_result expected = has_failed ? ALLOCATOR_JOB_FAILED : ALLOCATOR_JOB_DONE;
  bool is_right = result == expected && run_has_right_blocks(run, blocks_before);
  return (struct counter_round){.has_failed = has_failed, .is_right = is_right};
}

/**
 * Write a round that ended in the wrong way into a report.
 *
 * @param struct allocator_counter_report *report
 *   The report.
 * @param size_t number
 *   The number of the round.
 */
static void report_add_wrong_round(struct allocator_counter_report *report, size_t number) {
  report->wrong_count++;
  if (report->first_wrong == 0) {
    report->first_wrong = number;
  }
}

/**
 * Write a round into a report.
 *
 * @param struct allocator_counter_report *report
 *   The report.
 * @param size_t number
 *   The number of the round.
 * @param struct counter_round round
 *   What it has shown.
 */
static void report_add_round(struct allocator_counter_report *report, size_t number, struct counter_round round) {
  // Not even the first request came: the job has its memory from elsewhere.
  bool is_empty = number == 1 && !round.has_failed;
  if (!round.is_right || is_empty) {
    report_add_wrong_round(report, number);
  }
  if (round.has_failed) {
    report->failed_count++;
  }
}

/**
 * Run a job until a round has all its memory.
 *
 * @param struct counter_run *run
 *   The run, whose blocks in use aren't counted yet.
 * @param size_t most_rounds
 *   The most rounds.
 *
 * @return struct allocator_counter_report
 *   What the rounds have shown. Without a counter or a job nothing runs, and that is wrong.
 */
static struct allocator_counter_report run_play(struct counter_run *run, size_t most_rounds) {
  struct allocator_counter_report report = {.failed_count = 0, .wrong_count = 0, .first_wrong = 0};
  if (!allocator_internal_is_started_counter(run->counter) || run->job == NULL) {
    report.wrong_count = 1;
    return report;
  }
  run->first_block_count = allocator_counter_blocks(run->counter);

  // The first round without a failure is the last one: the job had all its memory.
  struct counter_round round = {.has_failed = true};
  for (size_t number = 1; round.has_failed && number <= most_rounds; number++) {
    round = run_play_round(run, number);
    report_add_round(&report, number, round);
  }
  allocator_counter_fail_none(run->counter);

  // The limit came first, so the job never had all its memory.
  if (round.has_failed) {
    report_add_wrong_round(&report, most_rounds + 1);
  }
  return report;
}

/** {@inheritdoc} */
struct allocator_counter_report allocator_counter_fail_each(struct allocator_counter *counter, size_t most_rounds, allocator_job_function job, void *context) {
  struct counter_run run = {.counter = counter, .job = job, .context = context, .fail_request = allocator_counter_fail_once};
  return run_play(&run, most_rounds);
}

/** {@inheritdoc} */
struct allocator_counter_report allocator_counter_fail_from_each(struct allocator_counter *counter, size_t most_rounds, allocator_job_function job, void *context) {
  struct counter_run run = {.counter = counter, .job = job, .context = context, .fail_request = allocator_counter_fail_from};
  return run_play(&run, most_rounds);
}
