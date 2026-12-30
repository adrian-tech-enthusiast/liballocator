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
 * @file allocator_stress_requests.c
 * @brief The requests of a job in a round: count each one, decide whether it fails, and write down
 *   what became of it.
 */

#include <stdint.h>
#include <num.h>
#include "../include/allocator_size.h"
#include "../include/allocator_stress.h"
#include "allocator_stress_requests.h"
#include "block_table.h"
#include "number_list.h"

/**
 * Give the next number of SplitMix64: its state grows by the same step each time, and the number
 * is the mixed state.
 *
 * @param uint64_t *state
 *   The state of the generator, which changes.
 *
 * @return uint64_t
 *   The number.
 */
static uint64_t next_random(uint64_t *state) {
  *state += 0x9E3779B97F4A7C15U;
  return num_mix64(*state);
}

/** {@inheritdoc} */
size_t allocator_internal_stress_count_request(struct allocator_stress *stress) {
  allocator_internal_block_table_lock(&stress->table);
  stress->request_count++;
  size_t number = stress->request_count - stress->requests_before;
  allocator_internal_block_table_unlock(&stress->table);
  if (stress->is_running != 0) {
    stress->strict.request_count = number - 1;
  }
  return number;
}

/**
 * Draw whether a request of a round with random failures fails.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator, whose generator goes on.
 *
 * @return int
 *   1 when it has to fail; otherwise 0.
 */
static int draw_failure(struct allocator_stress *stress) {
  uint64_t random_number = next_random(&stress->random_state);
  return random_number % stress->round.second == 0;
}

/**
 * Tell whether a request takes the bytes of the job above the limit of its round.
 *
 * @param const struct allocator_stress *stress
 *   The stress allocator.
 * @param const struct stress_request *request
 *   The request.
 *
 * @return int
 *   1 when it does; otherwise 0, and always for a block that doesn't grow.
 */
static int is_above_total(const struct allocator_stress *stress, const struct stress_request *request) {
  if (request->size <= request->old_size) {
    return 0;
  }

  // No request passes the limit, so the bytes in use are never above it.
  size_t limit = allocator_size_add(stress->bytes_before, stress->round.first);
  size_t added_size = request->size - request->old_size;
  return added_size > limit - stress->bytes;
}

/**
 * Decide by the kind of the round whether a request has to fail.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator, in a round.
 * @param const struct stress_request *request
 *   The request.
 *
 * @return int
 *   1 when it has to fail; otherwise 0.
 */
static int follow_round(struct allocator_stress *stress, const struct stress_request *request) {
  const struct allocator_round *round = &stress->round;
  switch (round->kind) {
    case ALLOCATOR_ROUND_ONE:
      return request->number == round->first;
    case ALLOCATOR_ROUND_ONE_AND_ALL:
      return request->number >= round->first;
    case ALLOCATOR_ROUND_TWO:
      return request->number == round->first || request->number == round->second;
    case ALLOCATOR_ROUND_RANDOM:
      return draw_failure(stress);
    case ALLOCATOR_ROUND_TOTAL:
      return is_above_total(stress, request);
    case ALLOCATOR_ROUND_BLOCK:
      return request->size > round->first;
    case ALLOCATOR_ROUND_NONE:
    default:
      return 0;
  }
}

/** {@inheritdoc} */
int allocator_internal_stress_choose_request(struct allocator_stress *stress, const struct stress_request *request) {
  if (stress->is_running == 0) {
    return 0;
  }
  int has_to_fail = follow_round(stress, request);
  if (has_to_fail == 0) {
    return 0;
  }
  stress->chosen_count++;
  if (stress->first_chosen == 0) {
    stress->first_chosen = request->number;
  }
  return 1;
}

/**
 * Count a request that got no block.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator, in a round.
 * @param size_t number
 *   The number of the request.
 */
static void note_failure(struct allocator_stress *stress, size_t number) {
  stress->failed_count++;
  if (stress->first_failed == 0) {
    stress->first_failed = number;
  }
}

/**
 * Raise the peak of the round, when the job has more bytes in use now.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator, in a round.
 */
static void raise_peak(struct allocator_stress *stress) {
  // The job may have freed blocks from before the round.
  if (stress->bytes <= stress->bytes_before) {
    return;
  }
  size_t bytes_of_round = stress->bytes - stress->bytes_before;
  if (bytes_of_round > stress->peak) {
    stress->peak = bytes_of_round;
  }
}

/**
 * Write the size of a request into the lists for later rounds, and the peak when it is a
 * new one.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator, in a round.
 * @param size_t size
 *   The size in bytes.
 * @param size_t old_peak
 *   The peak before the request.
 */
static void write_lists(struct allocator_stress *stress, size_t size, size_t old_peak) {
  struct allocator_stress_lists *lists = stress->lists;
  int status = allocator_internal_number_list_insert(&lists->sizes, size, &stress->source);
  if (status == 0 && stress->peak > old_peak) {
    status = allocator_internal_number_list_add(&lists->peaks, stress->peak, &stress->source);
  }
  if (status != 0) {
    lists->is_incomplete = 1;
  }
}

/** {@inheritdoc} */
void allocator_internal_stress_note_request(struct allocator_stress *stress, const struct stress_request *request, const void *block) {
  if (stress->is_running == 0) {
    return;
  }
  if (block == NULL) {
    note_failure(stress, request->number);
  }
  size_t old_peak = stress->peak;
  raise_peak(stress);
  if (stress->lists != NULL) {
    write_lists(stress, request->size, old_peak);
  }
}
