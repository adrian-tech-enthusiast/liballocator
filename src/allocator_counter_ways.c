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
 * @file allocator_counter_ways.c
 * @brief Run a job without memory in both ways, for the one line of a test.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <num.h>
#include "../include/allocator_counter.h"
#include "../include/allocator_counter_failures.h"
#include "allocator_counter_started.h"
#include "allocator_counter_text.h"

/**
 * Tell how many rounds a way may have.
 *
 * @param const struct allocator_counter_job *job
 *   The job.
 *
 * @return size_t
 *   One more than its requests, for the round that has all its memory. When the test doesn't
 *   know their number, its own limit.
 */
static size_t count_most_rounds(const struct allocator_counter_job *job) {
  if (job->request_count == 0) {
    return job->most_rounds;
  }
  return num_smaller_size(job->request_count, SIZE_MAX - 1) + 1;
}

/**
 * Run a job in both ways, and put what they have shown into words.
 *
 * @param struct allocator_counter *counter
 *   The counter, which was started.
 * @param const struct allocator_counter_job *job
 *   The job, which has a function.
 *
 * @return struct allocator_counter_result
 *   Whether it was right, and the text.
 */
static struct allocator_counter_result run_both_ways(struct allocator_counter *counter, const struct allocator_counter_job *job) {
  size_t most_rounds = count_most_rounds(job);
  struct counter_ways ways = {.request_count = job->request_count};
  ways.alone = allocator_counter_fail_each(counter, most_rounds, job->run, job->context);
  ways.with_all_after = allocator_counter_fail_from_each(counter, most_rounds, job->run, job->context);
  if (ways.request_count == 0) {
    ways.request_count = ways.alone.failed_count;
  }
  return allocator_internal_counter_describe_ways(&ways);
}

/** {@inheritdoc} */
struct allocator_counter_result allocator_counter_fail_both_ways(struct allocator_counter *counter, const struct allocator_counter_job *job) {
  if (counter == NULL) {
    return (struct allocator_counter_result){.is_right = false, .text = "there is no counter"};
  }
  if (!allocator_internal_is_started_counter(counter)) {
    return (struct allocator_counter_result){.is_right = false, .text = "the counter wasn't started"};
  }
  if (job == NULL) {
    return (struct allocator_counter_result){.is_right = false, .text = "there is no job"};
  }
  if (job->run == NULL) {
    return (struct allocator_counter_result){.is_right = false, .text = "the job has no function"};
  }
  return run_both_ways(counter, job);
}
