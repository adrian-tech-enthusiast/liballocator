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
 * @file allocator_job.h
 * @brief A job that a test runs again and again, each time with another request for memory that
 *   fails.
 */

#ifndef ALLOCATOR_JOB_H
#define ALLOCATOR_JOB_H

/**
 * What a job says about itself.
 */
enum allocator_job_result {

  /**
   * It did its work, and its result is right.
   */
  ALLOCATOR_JOB_DONE = 0,

  /**
   * It noticed that there was no memory, and freed what it had.
   */
  ALLOCATOR_JOB_FAILED = 1,

  /**
   * Its result is wrong.
   */
  ALLOCATOR_JOB_WRONG = 2,
};

/**
 * A job, for allocator_counter_fail_both_ways() and allocator_stress_run(): it asks for memory,
 * frees all of it, and compares its result with the right one. It does the same in each call.
 */
typedef enum allocator_job_result (*allocator_job_function)(void *context);

#endif // ALLOCATOR_JOB_H
