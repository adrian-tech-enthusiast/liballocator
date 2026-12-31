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
 * @file allocator_stress_requests.h
 * @brief The requests of a job in a round, for the library only.
 */

#ifndef ALLOCATOR_STRESS_REQUESTS_H
#define ALLOCATOR_STRESS_REQUESTS_H

#include <stdbool.h>
#include <stddef.h>
#include "../include/allocator_stress.h"
#include "number_list.h"

/**
 * What the first round writes down for the others.
 */
struct allocator_stress_lists {

  /**
   * Each size that the job asks for, once, from the smallest to the largest.
   *
   * @var struct allocator_number_list sizes.
   */
  struct allocator_number_list sizes;

  /**
   * Each new peak of the job, from the smallest to the largest.
   *
   * @var struct allocator_number_list peaks.
   */
  struct allocator_number_list peaks;

  /**
   * For each round in which one request fails: how many requests come after it.
   *
   * @var struct allocator_number_list later_counts.
   */
  struct allocator_number_list later_counts;

  /**
   * True when there was no memory for a number.
   *
   * @var bool is_incomplete.
   */
  bool is_incomplete;
};

/**
 * One request of the job.
 */
struct stress_request {

  /**
   * Its number since the start of the round, from 1.
   *
   * @var size_t number.
   */
  size_t number;

  /**
   * The size of the block until now in bytes; 0 for a new one.
   *
   * @var size_t old_size.
   */
  size_t old_size;

  /**
   * The size that it asks for in bytes.
   *
   * @var size_t size.
   */
  size_t size;
};

/**
 * Count a request. In a round, the strict allocator counts it with the same number.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator.
 *
 * @return size_t
 *   Its number since the start of the round.
 */
size_t allocator_internal_stress_count_request(struct allocator_stress *stress);

/**
 * Decide whether a request has to fail, and count it as chosen then. Outside of a round,
 * none has to.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator.
 * @param const struct stress_request *request
 *   The request.
 *
 * @return bool
 *   True when it has to fail.
 */
bool allocator_internal_stress_choose_request(struct allocator_stress *stress, const struct stress_request *request);

/**
 * Write down what a request did, for the end of the round and for later rounds.
 * Outside of a round, nothing is written down.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator.
 * @param const struct stress_request *request
 *   The request.
 * @param const void *block
 *   The block that it got, or NULL.
 */
void allocator_internal_stress_note_request(struct allocator_stress *stress, const struct stress_request *request, const void *block);

#endif // ALLOCATOR_STRESS_REQUESTS_H
