/**
 * @file stress_round.h
 * @brief One round of a stress run, for the library only: play it, and tell what it has shown.
 */

#ifndef STRESS_ROUND_H
#define STRESS_ROUND_H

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
   * 1 when there was no memory for a number; otherwise 0.
   *
   * @var int is_incomplete.
   */
  int is_incomplete;
};

/**
 * Run a job once, while something fails. What happened stands in the fields of the
 * stress allocator then.
 *
 * @param struct allocator_stress *stress
 *   The stress allocator.
 * @param const struct allocator_round *round
 *   What fails.
 * @param allocator_job job
 *   The job.
 * @param void *context
 *   Handed to it as it is.
 *
 * @return enum allocator_job_result
 *   What the job says about itself.
 */
enum allocator_job_result allocator_stress_play(struct allocator_stress *stress, const struct allocator_round *round, allocator_job job, void *context);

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
enum allocator_stress_problem allocator_stress_judge(const struct allocator_stress *stress, enum allocator_job_result result);

#endif // STRESS_ROUND_H
