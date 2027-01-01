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
 * @file allocator_stress_round.h
 * @brief One round of a stress run, for the library only.
 */

#ifndef ALLOCATOR_STRESS_ROUND_H
#define ALLOCATOR_STRESS_ROUND_H

#include <stdbool.h>
#include "../include/allocator_stress.h"

/**
 * Tell whether there is a stress allocator that was started.
 *
 * @param const struct allocator_stress *stress
 *   The stress allocator, or NULL.
 *
 * @return bool
 *   True when it has a source, which its start gives it.
 */
bool allocator_internal_is_started_stress(const struct allocator_stress *stress);

/**
 * Run a job once, while something fails. What happened stands in the fields of the
 * stress allocator then.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator.
 * @param const struct allocator_round *round
 *   What fails.
 * @param allocator_job_function job
 *   The job.
 * @param void *context
 *   Handed to it as it is.
 *
 * @return enum allocator_job_result
 *   What the job says about itself.
 */
enum allocator_job_result allocator_internal_stress_play(struct allocator_stress *stress, const struct allocator_round *round, allocator_job_function job, void *context);

#endif // ALLOCATOR_STRESS_ROUND_H
