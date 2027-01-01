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
 * @file block_steps.c
 * @brief Play the steps of a table on an allocator.
 */

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include <test.h>
#include "block_steps.h"

/** {@inheritdoc} */
struct block_player create_block_player(const char *subject, struct allocator functions, const unsigned char *memory, size_t memory_size) {
  struct block_player player = {.subject = subject, .functions = functions, .memory = memory, .memory_size = memory_size};
  return player;
}

/**
 * Tell whether a block starts where it has to.
 *
 * @param const struct block_player *player
 *   The player.
 * @param const unsigned char *bytes
 *   The block.
 * @param size_t place
 *   The place of the step.
 *
 * @return bool
 *   True when it does.
 */
static bool is_right_place(const struct block_player *player, const unsigned char *bytes, size_t place) {
  if (place == REFUSED) {
    return false;
  }
  if (place == ELSEWHERE) {
    // The two may have nothing to do with each other, so their numbers are compared.
    uintptr_t distance = (uintptr_t)bytes - (uintptr_t)player->memory;
    return distance >= player->memory_size;
  }
  return bytes == player->memory + place;
}

/**
 * Ask the allocator for what a step wants.
 *
 * @param const struct allocator *functions
 *   The allocator.
 * @param const struct block_step *step
 *   The step.
 * @param unsigned char *block
 *   The block that gets another size. NULL when the step wants a new one.
 *
 * @return unsigned char*
 *   The block, or NULL.
 */
static unsigned char* ask_for_step(const struct allocator *functions, const struct block_step *step, unsigned char *block) {
  if (step->action == ALLOCATE) {
    return functions->allocate(step->size, functions->context);
  }
  return functions->resize(block, step->size, functions->context);
}

/**
 * Ask for a block, or for another size of one.
 *
 * @param struct block_player *player
 *   The player.
 * @param const struct block_step *step
 *   The step.
 *
 * @return bool
 *   True when the answer is right, and no byte got lost; otherwise false, also when the block
 *   that gets another size isn't there: no allocator may see NULL.
 */
static bool request_block(struct block_player *player, const struct block_step *step) {
  struct marked_block *block = &player->blocks[step->block_index];
  if (step->action == RESIZE && block->bytes == NULL) {
    return false;
  }
  unsigned char *bytes = ask_for_step(&player->functions, step, block->bytes);
  if (bytes == NULL) {
    size_t wrong_count = count_wrong_bytes(block);
    return step->place == REFUSED && wrong_count == 0;
  }
  unsigned char mark = (unsigned char)('a' + step->block_index);
  size_t wrong_count = renew_marked_block(block, bytes, step->size, mark);
  bool is_right = is_right_place(player, bytes, step->place);
  return is_right && wrong_count == 0;
}

/**
 * Free a block.
 *
 * @param struct block_player *player
 *   The player.
 * @param struct marked_block *block
 *   The block.
 *
 * @return bool
 *   True when there was one, and no byte got lost.
 */
static bool free_block(struct block_player *player, struct marked_block *block) {
  if (block->bytes == NULL) {
    return false;
  }
  size_t wrong_count = count_wrong_bytes(block);
  player->functions.release(block->bytes, player->functions.context);
  block->bytes = NULL;
  block->size = 0;
  return wrong_count == 0;
}

/** {@inheritdoc} */
size_t play_block_step(struct block_player *player, const struct block_step *step) {
  bool is_right;
  if (step->action == FREE) {
    is_right = free_block(player, &player->blocks[step->block_index]);
  } else {
    is_right = request_block(player, step);
  }
  return unit_test_report(player->subject, step->name, is_right);
}

/** {@inheritdoc} */
size_t play_block_steps(struct block_player *player, const struct block_step *steps, size_t step_count) {
  size_t failure_count = 0;
  for (size_t i = 0; i < step_count; i++) {
    failure_count += play_block_step(player, &steps[i]);
  }
  return failure_count;
}
