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

#include <stddef.h>
#include <stdint.h>
#include <num.h>
#include "../include/allocator_counter.h"
#include "allocator_counter_text.h"

/**
 * Find what is missing for a run.
 *
 * @param const struct allocator_counter *counter
 *   The counter.
 * @param const struct allocator_counter_job *job
 *   The job.
 *
 * @return const char*
 *   The words for it; NULL when everything is there.
 */
static const char* find_missing_part(const struct allocator_counter *counter, const struct allocator_counter_job *job) {
  if (counter == NULL) {
    return "there is no counter";
  }
  if (job == NULL) {
    return "there is no job";
  }
  return (job->run == NULL) ? "the job has no function" : NULL;
}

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

/** {@inheritdoc} */
int allocator_counter_fail_both_ways(struct allocator_counter *counter, const struct allocator_counter_job *job, char *text, size_t size) {
  if (text == NULL || size == 0) {
    return 0;
  }
  const char *missing_part = find_missing_part(counter, job);
  if (missing_part != NULL) {
    allocator_internal_counter_copy_text(missing_part, text, size);
    return 0;
  }

  size_t most_rounds = count_most_rounds(job);
  struct counter_ways ways = {.request_count = job->request_count};
  ways.alone = allocator_counter_fail_each(counter, job->run, job->context, most_rounds);
  ways.with_all_after = allocator_counter_fail_from_each(counter, job->run, job->context, most_rounds);
  if (ways.request_count == 0) {
    ways.request_count = ways.alone.failed_count;
  }
  return allocator_internal_counter_describe_ways(&ways, text, size);
}
