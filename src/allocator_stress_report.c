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
 * @file allocator_stress_report.c
 * @brief What a round has shown: judge it, and write it into the report of the run.
 */

#include <stdbool.h>
#include "../include/allocator_stress.h"
#include "allocator_stress_report.h"

/** {@inheritdoc} */
struct allocator_stress_report allocator_internal_stress_empty_report(void) {
  struct allocator_stress_report report = {
    .problem = ALLOCATOR_STRESS_NO_PROBLEM,
    .round = {.kind = ALLOCATOR_ROUND_NONE, .first = 0, .second = 0, .is_strict = false},
    .finding = {.mistake = ALLOCATOR_NO_MISTAKE, .block = NULL, .size = 0, .request_number = 0},
  };
  return report;
}

/** {@inheritdoc} */
struct allocator_stress_report allocator_internal_stress_not_run_report(void) {
  struct allocator_stress_report report = allocator_internal_stress_empty_report();
  report.problem = ALLOCATOR_STRESS_NOT_RUN;
  report.problem_count = 1;
  return report;
}

/** {@inheritdoc} */
void allocator_internal_stress_report_add_problem(struct allocator_stress_report *report, const struct allocator_stress *stress, enum allocator_stress_problem problem) {
  if (problem == ALLOCATOR_STRESS_NO_PROBLEM) {
    return;
  }
  report->problem_count++;
  if (report->problem_count == 1) {
    report->problem = problem;
    report->round = stress->round;
    report->request_number = stress->first_failed;
    report->finding = stress->finding;
  }
}

/** {@inheritdoc} */
void allocator_internal_stress_report_count_round(struct allocator_stress_report *report, const struct allocator_stress *stress, enum allocator_job_result result) {
  report->round_count++;
  if (result == ALLOCATOR_JOB_DONE && stress->first_failed > 0) {
    report->done_count++;
  }
}

/** {@inheritdoc} */
size_t allocator_internal_stress_requests_of_round(const struct allocator_stress *stress) {
  return stress->request_count - stress->requests_before;
}

/** {@inheritdoc} */
enum allocator_stress_problem allocator_internal_stress_judge(const struct allocator_stress *stress, enum allocator_job_result result) {
  if (stress->finding.mistake == ALLOCATOR_BLOCK_LEFT) {
    return ALLOCATOR_STRESS_BLOCK_LEFT;
  }
  if (stress->finding.mistake != ALLOCATOR_NO_MISTAKE) {
    return ALLOCATOR_STRESS_MISTAKE;
  }
  if (result == ALLOCATOR_JOB_FAILED && stress->first_failed == 0) {
    return ALLOCATOR_STRESS_NO_REASON;
  }
  if (result == ALLOCATOR_JOB_DONE || result == ALLOCATOR_JOB_FAILED) {
    return ALLOCATOR_STRESS_NO_PROBLEM;
  }
  return ALLOCATOR_STRESS_WRONG_RESULT;
}

/**
 * Tell whether the requests came that a round makes fail.
 *
 * @param const struct allocator_stress *stress
 *   The stress allocator, after the round.
 *
 * @return bool
 *   False when one didn't, although an earlier round had it.
 */
static bool has_failed_as_planned(const struct allocator_stress *stress) {
  // The source refused something too, so the job took another way.
  if (stress->failed_count > stress->chosen_count) {
    return true;
  }
  switch (stress->round.kind) {
    case ALLOCATOR_ROUND_ONE:
    case ALLOCATOR_ROUND_ONE_AND_ALL:
      return stress->first_chosen == stress->round.first;
    case ALLOCATOR_ROUND_TWO:
      return stress->first_chosen == stress->round.first && stress->chosen_count == 2;
    case ALLOCATOR_ROUND_TOTAL:
    case ALLOCATOR_ROUND_BLOCK:
      return stress->chosen_count > 0;
    case ALLOCATOR_ROUND_NONE:
    case ALLOCATOR_ROUND_RANDOM:
    default:
      return true;
  }
}

/** {@inheritdoc} */
enum allocator_stress_problem allocator_internal_stress_judge_failure(const struct allocator_stress *stress, enum allocator_job_result result) {
  enum allocator_stress_problem problem = allocator_internal_stress_judge(stress, result);
  if (problem == ALLOCATOR_STRESS_NO_PROBLEM && !has_failed_as_planned(stress)) {
    return ALLOCATOR_STRESS_NOT_THE_SAME;
  }
  return problem;
}

/** {@inheritdoc} */
enum allocator_stress_problem allocator_internal_stress_judge_alone(const struct allocator_stress *stress, enum allocator_job_result result) {
  enum allocator_stress_problem problem = allocator_internal_stress_judge(stress, result);
  size_t request_count = allocator_internal_stress_requests_of_round(stress);
  if (problem == ALLOCATOR_STRESS_NO_PROBLEM && request_count == 0) {
    return ALLOCATOR_STRESS_NOT_RUN;
  }
  return problem;
}
