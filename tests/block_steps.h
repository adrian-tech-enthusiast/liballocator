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
 * @file block_steps.h
 * @brief Allocate, resize and free blocks by a table, and compare where each one starts
 *   with a place that was worked out by hand.
 */

#ifndef BLOCK_STEPS_H
#define BLOCK_STEPS_H

#include <stddef.h>
#include <stdint.h>
#include "../include/allocator_type.h"
#include "marked_block.h"

/**
 * How many blocks the steps of a table can have at once.
 */
#define STEP_BLOCK_COUNT 5

/**
 * The place of a request that has to be refused, and of a block that has to come from
 * outside of the array.
 */
#define REFUSED SIZE_MAX
#define ELSEWHERE (SIZE_MAX - 1)

/**
 * What a step does.
 */
enum block_action {

  /**
   * It asks for a new block.
   */
  ALLOCATE,

  /**
   * It gives a block another size.
   */
  RESIZE,

  /**
   * It frees a block.
   */
  FREE,
};

/**
 * One step. After it, each byte of the block has to be there.
 */
struct block_step {

  /**
   * What the step shows.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * What it does. ALLOCATE needs a block that isn't there, the others one that is.
   *
   * @var enum block_action action.
   */
  enum block_action action;

  /**
   * Which block it is, from 0 on.
   *
   * @var size_t block_index.
   */
  size_t block_index;

  /**
   * The size that is asked for, in bytes; 0 for FREE.
   *
   * @var size_t size.
   */
  size_t size;

  /**
   * Where the block has to start: how many bytes behind the start of the array, REFUSED
   * or ELSEWHERE. 0 for FREE.
   *
   * @var size_t place.
   */
  size_t place;
};

/**
 * The blocks of a table while its steps are played.
 */
struct block_player {

  /**
   * What is tested, for the lines of the test.
   *
   * @var const char *subject.
   */
  const char *subject;

  /**
   * The allocator.
   *
   * @var struct allocator functions.
   */
  struct allocator functions;

  /**
   * The array that all places count from.
   *
   * @var const unsigned char *memory.
   */
  const unsigned char *memory;

  /**
   * The size of the array in bytes.
   *
   * @var size_t memory_size.
   */
  size_t memory_size;

  /**
   * The blocks.
   *
   * @var struct marked_block blocks[STEP_BLOCK_COUNT].
   */
  struct marked_block blocks[STEP_BLOCK_COUNT];
};

/**
 * Start without a block.
 *
 * @param const char *subject
 *   What is tested.
 * @param struct allocator functions
 *   The allocator.
 * @param const unsigned char *memory
 *   The array that all places count from.
 * @param size_t memory_size
 *   Its size in bytes.
 *
 * @return struct block_player
 *   The player.
 */
struct block_player create_block_player(const char *subject, struct allocator functions, const unsigned char *memory, size_t memory_size);

/**
 * Play one step.
 *
 * @param struct block_player *player
 *   The player.
 * @param const struct block_step *step
 *   The step.
 *
 * @return size_t
 *   0 when the answer was right, and no byte got lost; otherwise 1.
 */
size_t play_block_step(struct block_player *player, const struct block_step *step);

/**
 * Play the steps of a table, one after the other.
 *
 * @param struct block_player *player
 *   The player.
 * @param const struct block_step *steps
 *   The table.
 * @param size_t step_count
 *   How many steps it has.
 *
 * @return size_t
 *   The number of steps that failed.
 */
size_t play_block_steps(struct block_player *player, const struct block_step *steps, size_t step_count);

#endif // BLOCK_STEPS_H
