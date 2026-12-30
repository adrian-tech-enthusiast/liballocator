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
 * @file stress_jobs.h
 * @brief Right and wrong jobs for the stress allocator.
 */

#ifndef STRESS_JOBS_H
#define STRESS_JOBS_H

#include <stddef.h>
#include "../include/allocator_stress.h"

/**
 * How much of a log there is room for.
 */
#define LOG_SIZE 8000

/**
 * What a job gets.
 */
struct job_context {

  /**
   * For use_second_way(): the size of the block that it wants, in bytes.
   *
   * @var size_t wanted_size.
   */
  size_t wanted_size;

  /**
   * For resize_earlier_block(): the block.
   *
   * @var void *earlier_block.
   */
  void *earlier_block;

  /**
   * For ask_less_later(): in how many runs it asks for three blocks.
   *
   * @var size_t full_run_count.
   */
  size_t full_run_count;

  /**
   * For ask_less_later(): for how many blocks it asks after that.
   *
   * @var size_t later_block_count.
   */
  size_t later_block_count;

  /**
   * Where its blocks come from.
   *
   * @var struct allocator functions.
   */
  struct allocator functions;

  /**
   * How many times it ran.
   *
   * @var size_t run_count.
   */
  size_t run_count;

  /**
   * One word for each of its runs: "." for each request that was given, and "x" for
   * each one that failed.
   *
   * @var char log[LOG_SIZE].
   */
  char log[LOG_SIZE];

  /**
   * The length of that text.
   *
   * @var size_t log_length.
   */
  size_t log_length;
};

/**
 * Ask for 10 bytes and for 20, and need both.
 *
 * @param void *context
 *   The struct job_context.
 *
 * @return enum allocator_job_result
 *   What the job says about itself.
 */
enum allocator_job_result use_two_blocks(void *context);

/**
 * Ask for 10 bytes and free them, and then for 20.
 *
 * @param void *context
 *   The struct job_context.
 *
 * @return enum allocator_job_result
 *   What the job says about itself.
 */
enum allocator_job_result use_one_after_the_other(void *context);

/**
 * Make the block larger that was there before the run, and leave it so.
 *
 * @param void *context
 *   The struct job_context.
 *
 * @return enum allocator_job_result
 *   What the job says about itself.
 */
enum allocator_job_result resize_earlier_block(void *context);

/**
 * Ask for ten blocks of 8 bytes, and need all of them.
 *
 * @param void *context
 *   The struct job_context.
 *
 * @return enum allocator_job_result
 *   What the job says about itself.
 */
enum allocator_job_result use_ten_blocks(void *context);

/**
 * Let a block grow from 10 bytes to 30, shrink to 5 and grow to 40.
 *
 * @param void *context
 *   The struct job_context.
 *
 * @return enum allocator_job_result
 *   What the job says about itself.
 */
enum allocator_job_result resize_one_block(void *context);

/**
 * Ask for `wanted_size` bytes, and do with 10 when there aren't as many.
 *
 * @param void *context
 *   The struct job_context.
 *
 * @return enum allocator_job_result
 *   What the job says about itself.
 */
enum allocator_job_result use_second_way(void *context);

/**
 * Ask for no memory.
 *
 * @param void *context
 *   Not used.
 *
 * @return enum allocator_job_result
 *   ALLOCATOR_JOB_DONE.
 */
enum allocator_job_result use_no_memory(void *context);

/**
 * Lose a block of 10 bytes when the request for the second one fails, and the one for
 * a message about it too.
 *
 * @param void *context
 *   The struct job_context.
 *
 * @return enum allocator_job_result
 *   What the job says about itself.
 */
enum allocator_job_result lose_block_without_message(void *context);

/**
 * Lose a block as the job above does, but only when a third request is given again.
 *
 * @param void *context
 *   The struct job_context.
 *
 * @return enum allocator_job_result
 *   What the job says about itself.
 */
enum allocator_job_result lose_block_after_two(void *context);

/**
 * Give a wrong result when exactly the first, the third and the fifth of five requests
 * fail. Only a random round does that.
 *
 * @param void *context
 *   The struct job_context.
 *
 * @return enum allocator_job_result
 *   What the job says about itself.
 */
enum allocator_job_result fail_at_rare_choice(void *context);

/**
 * Read through a pointer from before a new size.
 *
 * @param void *context
 *   The struct job_context.
 *
 * @return enum allocator_job_result
 *   What the job says about itself.
 */
enum allocator_job_result read_old_block(void *context);

/**
 * Write one byte behind two blocks of 5 and 13 bytes, and free the second one first.
 *
 * @param void *context
 *   The struct job_context.
 *
 * @return enum allocator_job_result
 *   What the job says about itself.
 */
enum allocator_job_result write_one_byte_too_many(void *context);

/**
 * Write one byte behind a block of 13 bytes, and never free it.
 *
 * @param void *context
 *   The struct job_context.
 *
 * @return enum allocator_job_result
 *   What the job says about itself.
 */
enum allocator_job_result lose_damaged_block(void *context);

/**
 * Never free three blocks of 10, 11 and 12 bytes.
 *
 * @param void *context
 *   The struct job_context.
 *
 * @return enum allocator_job_result
 *   What the job says about itself.
 */
enum allocator_job_result lose_three_blocks(void *context);

/**
 * Let a block grow from 10 bytes to 30, and never free it.
 *
 * @param void *context
 *   The struct job_context.
 *
 * @return enum allocator_job_result
 *   What the job says about itself.
 */
enum allocator_job_result lose_resized_block(void *context);

/**
 * Free a block twice.
 *
 * @param void *context
 *   The struct job_context.
 *
 * @return enum allocator_job_result
 *   What the job says about itself.
 */
enum allocator_job_result free_block_twice(void *context);

/**
 * Go on without the second block, and hide it.
 *
 * @param void *context
 *   The struct job_context.
 *
 * @return enum allocator_job_result
 *   What the job says about itself.
 */
enum allocator_job_result hide_failure(void *context);

/**
 * Say that there was no memory, although there was.
 *
 * @param void *context
 *   The struct job_context.
 *
 * @return enum allocator_job_result
 *   ALLOCATOR_JOB_FAILED.
 */
enum allocator_job_result fail_without_reason(void *context);

/**
 * Give a number that is none of the three results.
 *
 * @param void *context
 *   The struct job_context.
 *
 * @return enum allocator_job_result
 *   3.
 */
enum allocator_job_result give_unknown_result(void *context);

/**
 * Ask for three blocks in the first runs, and for fewer in each later one.
 *
 * @param void *context
 *   The struct job_context.
 *
 * @return enum allocator_job_result
 *   What the job says about itself.
 */
enum allocator_job_result ask_less_later(void *context);

/**
 * Ask for a block of 10 bytes, and for one of 20 from the 100th run on.
 *
 * @param void *context
 *   The struct job_context.
 *
 * @return enum allocator_job_result
 *   What the job says about itself.
 */
enum allocator_job_result ask_more_later(void *context);

#endif // STRESS_JOBS_H
