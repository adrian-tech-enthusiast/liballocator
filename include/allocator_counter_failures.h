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
 * @file allocator_counter_failures.h
 * @brief Make a chosen call of a counter fail, for special cases.
 *
 * Most tests take allocator_counter_fail_both_ways() of allocator_counter.h, which tries every
 * request of a job. The functions here are for a test
 * - that looks closely at one failure, such as the message about it;
 * - that has something to do between the two ways, such as emptying a log.
 */

#ifndef ALLOCATOR_COUNTER_FAILURES_H
#define ALLOCATOR_COUNTER_FAILURES_H

#include <stddef.h>
#include "allocator_counter.h"
#include "allocator_job.h"

/**
 * Make one later call fail, as if there were no memory left. It takes the place of what was to fail
 * before.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param size_t call_number
 *   Which one, counted from now on: 1 is the next call. With 0, no call fails.
 */
void allocator_counter_fail_once(struct allocator_counter *counter, size_t call_number);

/**
 * Make a later call fail, and all calls after it. It takes the place of what was to fail before.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param size_t call_number
 *   The first one, counted from now on: 1 is the next call. With 0, no call fails.
 */
void allocator_counter_fail_from(struct allocator_counter *counter, size_t call_number);

/**
 * Make no call fail because of its number any more. The limits stay.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 */
void allocator_counter_fail_none(struct allocator_counter *counter);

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
 * Run a job again and again, and let each of its requests for memory fail in turn: the first way
 * of allocator_counter_fail_both_ways(), whose rules for a wrong round hold here too. It ends also
 * when the job never succeeds.
 *
 * @param struct allocator_counter *counter
 *   The counter, from which the job gets its memory.
 * @param size_t most_rounds
 *   The most rounds, above the number of requests that the job makes. It ends a job that asks more
 *   often each time. A run that needs more has one wrong round more, because the job never had all
 *   its memory.
 * @param allocator_job_function job
 *   The job.
 * @param void *context
 *   Handed to it as it is.
 *
 * @return struct allocator_counter_report
 *   What it has seen. Without a counter or a job nothing runs, and wrong_count is 1.
 */
struct allocator_counter_report allocator_counter_fail_each(struct allocator_counter *counter, size_t most_rounds, allocator_job_function job, void *context);

/**
 * Run a job again and again as allocator_counter_fail_each() does, but let all requests after the
 * failing one fail too: all of them in round 1, all but the first one in round 2, and so on.
 *
 * So the memory stays away once it is missing. A job that asks for memory again while it cleans up,
 * or while it writes its message, shows its mistake only here. allocator_counter_fail_each() finds
 * the other one: a job that goes on after a failure, because its next request is granted.
 *
 * @param struct allocator_counter *counter
 *   The counter, from which the job gets its memory.
 * @param size_t most_rounds
 *   The most rounds, as for allocator_counter_fail_each().
 * @param allocator_job_function job
 *   The job.
 * @param void *context
 *   Handed to it as it is.
 *
 * @return struct allocator_counter_report
 *   What it has seen. For the same job, failed_count is the same number as there: how often the job
 *   asks when it has all its memory.
 */
struct allocator_counter_report allocator_counter_fail_from_each(struct allocator_counter *counter, size_t most_rounds, allocator_job_function job, void *context);

/**
 * Tell whether a report is what a test expects, and put it into words: "requests for memory that
 * fail in turn: 3". When something is wrong, more follows: " instead of 4" for another number, and
 * "; wrong rounds: 1, the first is round 2".
 *
 * @param size_t request_count
 *   How often the job has to ask for memory, 1 or more. A test that doesn't care gives the
 *   failed_count of the report.
 * @param const struct allocator_counter_report *report
 *   What allocator_counter_fail_each() or allocator_counter_fail_from_each() has given.
 *
 * @return struct allocator_counter_result
 *   It is right when the job asked so often, and no round was wrong. For NULL it isn't, and the
 *   text says that the report is missing.
 */
struct allocator_counter_result allocator_counter_describe(size_t request_count, const struct allocator_counter_report *report);

#endif // ALLOCATOR_COUNTER_FAILURES_H
