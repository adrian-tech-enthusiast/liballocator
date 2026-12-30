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
 * @file allocator_stress_report.h
 * @brief What a round has shown, and the report of a run, for the library only.
 */

#ifndef ALLOCATOR_STRESS_REPORT_H
#define ALLOCATOR_STRESS_REPORT_H

#include "../include/allocator_stress.h"

/**
 * Give a report of no round.
 *
 * @return struct allocator_stress_report
 *   The report, without a problem.
 */
struct allocator_stress_report allocator_internal_stress_empty_report(void);

/**
 * Give the report of a run or a round that can't start.
 *
 * @return struct allocator_stress_report
 *   The report. It counts one problem, so a test that asks only for the count fails.
 */
struct allocator_stress_report allocator_internal_stress_not_run_report(void);

/**
 * Write a problem into a report. Only the first one is described.
 *
 * @param struct allocator_stress_report *report
 *   The report.
 * @param const struct allocator_stress *stress
 *   The stress allocator, after the round.
 * @param enum allocator_stress_problem problem
 *   The problem, or ALLOCATOR_STRESS_NO_PROBLEM.
 */
void allocator_internal_stress_report_add_problem(struct allocator_stress_report *report, const struct allocator_stress *stress, enum allocator_stress_problem problem);

/**
 * Count a round in a report, and also as done when the job did all its work although a
 * request failed.
 *
 * @param struct allocator_stress_report *report
 *   The report.
 * @param const struct allocator_stress *stress
 *   The stress allocator, after the round.
 * @param enum allocator_job_result result
 *   What the job said about itself.
 */
void allocator_internal_stress_report_count_round(struct allocator_stress_report *report, const struct allocator_stress *stress, enum allocator_job_result result);

/**
 * Give the number of requests in the last round.
 *
 * @param const struct allocator_stress *stress
 *   The stress allocator, after the round.
 *
 * @return size_t
 *   The number of requests.
 */
size_t allocator_internal_stress_requests_of_round(const struct allocator_stress *stress);

/**
 * Tell what the last round has shown.
 *
 * @param const struct allocator_stress *stress
 *   The stress allocator.
 * @param enum allocator_job_result result
 *   What the job said about itself.
 *
 * @return enum allocator_stress_problem
 *   The problem. It never is ALLOCATOR_STRESS_NOT_THE_SAME, because one round alone
 *   can't show that.
 */
enum allocator_stress_problem allocator_internal_stress_judge(const struct allocator_stress *stress, enum allocator_job_result result);

/**
 * Tell what a round with a failure has shown.
 *
 * @param const struct allocator_stress *stress
 *   The stress allocator, after the round.
 * @param enum allocator_job_result result
 *   What the job said about itself.
 *
 * @return enum allocator_stress_problem
 *   The problem.
 */
enum allocator_stress_problem allocator_internal_stress_judge_failure(const struct allocator_stress *stress, enum allocator_job_result result);

/**
 * Tell what a round has shown that was played alone.
 *
 * @param const struct allocator_stress *stress
 *   The stress allocator, after the round.
 * @param enum allocator_job_result result
 *   What the job said about itself.
 *
 * @return enum allocator_stress_problem
 *   The problem. It is ALLOCATOR_STRESS_NOT_RUN when there is no other one, and the job
 *   never asked for memory.
 */
enum allocator_stress_problem allocator_internal_stress_judge_alone(const struct allocator_stress *stress, enum allocator_job_result result);

#endif // ALLOCATOR_STRESS_REPORT_H
