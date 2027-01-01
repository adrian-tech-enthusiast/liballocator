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
 * @file stress_jobs.c
 * @brief Right and wrong jobs for the stress allocator.
 */

#include <stdbool.h>
#include <string.h>
#include "stress_jobs.h"

/**
 * The most blocks that a job asks for.
 */
#define MOST_BLOCKS 10

/**
 * Write a character into the log of a job.
 *
 * @param struct job_context *job
 *   The job.
 * @param char character
 *   The character. It is left out when the log is full.
 */
static void write_log(struct job_context *job, char character) {
  if (job->log_length + 1 < LOG_SIZE) {
    job->log[job->log_length] = character;
    job->log_length++;
    job->log[job->log_length] = '\0';
  }
}

/**
 * Start a run of a job.
 *
 * @param struct job_context *job
 *   The job.
 */
static void start_job(struct job_context *job) {
  if (job->run_count > 0) {
    write_log(job, ' ');
  }
  job->run_count++;
}

/**
 * Ask for a block.
 *
 * @param struct job_context *job
 *   The job.
 * @param size_t size
 *   The size in bytes.
 *
 * @return void*
 *   The block, or NULL.
 */
static void* ask(struct job_context *job, size_t size) {
  void *block = job->functions.allocate(size, job->functions.context);
  if (block == NULL) {
    write_log(job, 'x');
  } else {
    write_log(job, '.');
  }
  return block;
}

/**
 * Ask for another size of a block.
 *
 * @param struct job_context *job
 *   The job.
 * @param void *block
 *   The block.
 * @param size_t size
 *   The new size in bytes.
 *
 * @return void*
 *   The block, or NULL.
 */
static void* ask_again(struct job_context *job, void *block, size_t size) {
  void *new_block = job->functions.resize(block, size, job->functions.context);
  if (new_block == NULL) {
    write_log(job, 'x');
  } else {
    write_log(job, '.');
  }
  return new_block;
}

/**
 * Free a block, or do nothing without one.
 *
 * @param const struct job_context *job
 *   The job.
 * @param void *block
 *   The block, or NULL.
 */
static void give_back(const struct job_context *job, void *block) {
  if (block != NULL) {
    job->functions.release(block, job->functions.context);
  }
}

/**
 * Ask for blocks, all of them also when one fails, and free them.
 *
 * @param struct job_context *job
 *   The job.
 * @param const size_t *sizes
 *   Their sizes in bytes.
 * @param size_t count
 *   How many there are, at most MOST_BLOCKS.
 *
 * @return enum allocator_job_result
 *   ALLOCATOR_JOB_DONE when all of them were given; otherwise ALLOCATOR_JOB_FAILED.
 */
static enum allocator_job_result use_blocks(struct job_context *job, const size_t *sizes, size_t count) {
  void *blocks[MOST_BLOCKS];
  enum allocator_job_result result = ALLOCATOR_JOB_DONE;
  start_job(job);
  for (size_t i = 0; i < count; i++) {
    blocks[i] = ask(job, sizes[i]);
    if (blocks[i] == NULL) {
      result = ALLOCATOR_JOB_FAILED;
    }
  }
  for (size_t i = 0; i < count; i++) {
    give_back(job, blocks[i]);
  }
  return result;
}

/** {@inheritdoc} */
enum allocator_job_result use_two_blocks(void *context) {
  static const size_t sizes[] = {10, 20};
  return use_blocks(context, sizes, 2);
}

/** {@inheritdoc} */
enum allocator_job_result use_one_after_the_other(void *context) {
  struct job_context *job = context;
  start_job(job);
  void *block = ask(job, 10);
  give_back(job, block);
  void *second_block = ask(job, 20);
  give_back(job, second_block);
  if (block == NULL || second_block == NULL) {
    return ALLOCATOR_JOB_FAILED;
  }
  return ALLOCATOR_JOB_DONE;
}

/** {@inheritdoc} */
enum allocator_job_result resize_earlier_block(void *context) {
  struct job_context *job = context;
  start_job(job);
  void *block = ask_again(job, job->earlier_block, 100);
  if (block == NULL) {
    return ALLOCATOR_JOB_FAILED;
  }
  job->earlier_block = block;
  return ALLOCATOR_JOB_DONE;
}

/** {@inheritdoc} */
enum allocator_job_result use_ten_blocks(void *context) {
  static const size_t sizes[] = {8, 8, 8, 8, 8, 8, 8, 8, 8, 8};
  return use_blocks(context, sizes, 10);
}

/** {@inheritdoc} */
enum allocator_job_result resize_one_block(void *context) {
  static const size_t sizes[] = {30, 5, 40};
  struct job_context *job = context;
  start_job(job);
  char *block = ask(job, 10);
  if (block == NULL) {
    return ALLOCATOR_JOB_FAILED;
  }
  memcpy(block, "123", 4);
  for (size_t i = 0; i < 3; i++) {
    char *new_block = ask_again(job, block, sizes[i]);
    if (new_block == NULL) {
      give_back(job, block);
      return ALLOCATOR_JOB_FAILED;
    }
    block = new_block;
  }
  int difference = strcmp(block, "123");
  give_back(job, block);
  return (difference == 0) ? ALLOCATOR_JOB_DONE : ALLOCATOR_JOB_WRONG;
}

/** {@inheritdoc} */
enum allocator_job_result use_second_way(void *context) {
  struct job_context *job = context;
  start_job(job);
  void *block = ask(job, job->wanted_size);
  if (block == NULL) {
    block = ask(job, 10);
  }
  if (block == NULL) {
    return ALLOCATOR_JOB_FAILED;
  }
  give_back(job, block);
  return ALLOCATOR_JOB_DONE;
}

/** {@inheritdoc} */
enum allocator_job_result use_no_memory(void *context) {
  (void)context;
  return ALLOCATOR_JOB_DONE;
}

/** {@inheritdoc} */
enum allocator_job_result lose_block_without_message(void *context) {
  struct job_context *job = context;
  start_job(job);
  void *block = ask(job, 10);
  if (block == NULL) {
    return ALLOCATOR_JOB_FAILED;
  }
  void *second_block = ask(job, 100);
  if (second_block == NULL) {
    void *message = ask(job, 20);
    if (message == NULL) {
      return ALLOCATOR_JOB_FAILED;
    }
    give_back(job, message);
    give_back(job, block);
    return ALLOCATOR_JOB_FAILED;
  }
  give_back(job, second_block);
  give_back(job, block);
  return ALLOCATOR_JOB_DONE;
}

/** {@inheritdoc} */
enum allocator_job_result lose_block_after_two(void *context) {
  struct job_context *job = context;
  start_job(job);
  void *blocks[4];
  size_t missing_count = 0;
  for (size_t i = 0; i < 4; i++) {
    blocks[i] = ask(job, 10 + i);
    missing_count += (blocks[i] == NULL) ? 1 : 0;
  }
  bool is_lost = blocks[1] == NULL && blocks[2] == NULL && blocks[3] != NULL;
  size_t first_freed = is_lost ? 1 : 0;
  for (size_t i = first_freed; i < 4; i++) {
    give_back(job, blocks[i]);
  }
  return (missing_count == 0) ? ALLOCATOR_JOB_DONE : ALLOCATOR_JOB_FAILED;
}

/** {@inheritdoc} */
enum allocator_job_result fail_at_rare_choice(void *context) {
  struct job_context *job = context;
  size_t start = job->log_length;
  static const size_t sizes[] = {10, 10, 10, 10, 10};
  enum allocator_job_result result = use_blocks(job, sizes, 5);
  if (start > 0) {
    start++;
  }
  int difference = strcmp(&job->log[start], "x.x.x");
  return (difference == 0) ? ALLOCATOR_JOB_WRONG : result;
}

/** {@inheritdoc} */
enum allocator_job_result read_old_block(void *context) {
  struct job_context *job = context;
  start_job(job);
  unsigned char *block = ask(job, 16);
  if (block == NULL) {
    return ALLOCATOR_JOB_FAILED;
  }
  block[0] = 7;
  unsigned char *new_block = ask_again(job, block, 17);
  if (new_block == NULL) {
    give_back(job, block);
    return ALLOCATOR_JOB_FAILED;
  }
  bool is_right = (block[0] == 7);
  give_back(job, new_block);
  if (!is_right) {
    return ALLOCATOR_JOB_WRONG;
  }
  return ALLOCATOR_JOB_DONE;
}

/** {@inheritdoc} */
enum allocator_job_result write_one_byte_too_many(void *context) {
  struct job_context *job = context;
  start_job(job);
  char *first_block = ask(job, 5);
  char *text = ask(job, 13);
  if (first_block != NULL) {
    memset(first_block, 1, 6);
  }
  if (text != NULL) {
    memset(text, 1, 14);
  }
  bool is_done = first_block != NULL && text != NULL;
  give_back(job, text);
  give_back(job, first_block);
  if (!is_done) {
    return ALLOCATOR_JOB_FAILED;
  }
  return ALLOCATOR_JOB_DONE;
}

/** {@inheritdoc} */
enum allocator_job_result lose_damaged_block(void *context) {
  struct job_context *job = context;
  start_job(job);
  char *text = ask(job, 13);
  if (text == NULL) {
    return ALLOCATOR_JOB_FAILED;
  }
  memset(text, 1, 14);
  return ALLOCATOR_JOB_DONE;
}

/** {@inheritdoc} */
enum allocator_job_result lose_three_blocks(void *context) {
  struct job_context *job = context;
  enum allocator_job_result result = ALLOCATOR_JOB_DONE;
  start_job(job);
  for (size_t i = 0; i < 3; i++) {
    const void *block = ask(job, 10 + i);
    if (block == NULL) {
      result = ALLOCATOR_JOB_FAILED;
    }
  }
  return result;
}

/** {@inheritdoc} */
enum allocator_job_result lose_resized_block(void *context) {
  struct job_context *job = context;
  start_job(job);
  void *block = ask(job, 10);
  if (block == NULL) {
    return ALLOCATOR_JOB_FAILED;
  }
  const void *new_block = ask_again(job, block, 30);
  if (new_block == NULL) {
    give_back(job, block);
    return ALLOCATOR_JOB_FAILED;
  }
  return ALLOCATOR_JOB_DONE;
}

/** {@inheritdoc} */
enum allocator_job_result free_block_twice(void *context) {
  struct job_context *job = context;
  start_job(job);
  void *block = ask(job, 40);
  if (block == NULL) {
    return ALLOCATOR_JOB_FAILED;
  }
  give_back(job, block);
  give_back(job, block);
  return ALLOCATOR_JOB_DONE;
}

/** {@inheritdoc} */
enum allocator_job_result hide_failure(void *context) {
  struct job_context *job = context;
  start_job(job);
  void *block = ask(job, 40);
  void *second_block = ask(job, 400);
  enum allocator_job_result result = ALLOCATOR_JOB_DONE;
  if (second_block == NULL) {
    result = ALLOCATOR_JOB_WRONG;
  }
  if (block == NULL) {
    result = ALLOCATOR_JOB_FAILED;
  }
  give_back(job, block);
  give_back(job, second_block);
  return result;
}

/** {@inheritdoc} */
enum allocator_job_result fail_without_reason(void *context) {
  enum allocator_job_result result = use_two_blocks(context);
  return (result == ALLOCATOR_JOB_WRONG) ? ALLOCATOR_JOB_WRONG : ALLOCATOR_JOB_FAILED;
}

/** {@inheritdoc} */
enum allocator_job_result give_unknown_result(void *context) {
  enum allocator_job_result result = use_two_blocks(context);
  return (result == ALLOCATOR_JOB_WRONG) ? ALLOCATOR_JOB_WRONG : (enum allocator_job_result)3;
}

/** {@inheritdoc} */
enum allocator_job_result ask_less_later(void *context) {
  static const size_t sizes[] = {10, 10, 10};
  struct job_context *job = context;
  size_t count = job->later_block_count;
  if (job->run_count < job->full_run_count) {
    count = 3;
  }
  return use_blocks(job, sizes, count);
}

/** {@inheritdoc} */
enum allocator_job_result ask_more_later(void *context) {
  struct job_context *job = context;
  size_t size = 10;
  if (job->run_count >= 100) {
    size = 20;
  }
  return use_blocks(job, &size, 1);
}
