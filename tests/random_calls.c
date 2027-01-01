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
 * @file random_calls.c
 * @brief Random calls to the chosen allocator.
 */

#include <stddef.h>
#include <stdint.h>
#include <prng.h>
#include "../include/allocator.h"
#include "marked_block.h"
#include "random_calls.h"

/**
 * The blocks that can be in use at once.
 */
#define SLOT_COUNT 40

/**
 * Give a slot a block of another size, and count the bytes that got lost.
 *
 * @param struct marked_block *slot
 *   The slot. An empty one gets a new block.
 * @param size_t size
 *   The new size.
 * @param unsigned char mark
 *   What its bytes hold from now on.
 *
 * @return size_t
 *   The number of wrong bytes; 1 when there was no block.
 */
static size_t resize_slot(struct marked_block *slot, size_t size, unsigned char mark) {
  unsigned char *bytes = allocator_resize(slot->bytes, size, 1);
  if (bytes == NULL) {
    return 1;
  }
  return renew_marked_block(slot, bytes, size, mark);
}

/**
 * Free the block of a slot, and count its wrong bytes first.
 *
 * @param struct marked_block *slot
 *   The slot. It is empty afterwards.
 *
 * @return size_t
 *   The number of wrong bytes.
 */
static size_t empty_slot(struct marked_block *slot) {
  size_t wrong_count = count_wrong_bytes(slot);
  allocator_free(slot->bytes);
  slot->bytes = NULL;
  slot->size = 0;
  return wrong_count;
}

/**
 * Change one slot by chance: of three calls, one frees, one allocates anew, and one
 * resizes.
 *
 * @param struct marked_block *slots
 *   All slots.
 * @param struct prng *prng
 *   Where the chance comes from.
 * @param size_t largest_size
 *   The largest size of a block.
 *
 * @return size_t
 *   The number of wrong bytes and of blocks that weren't there.
 */
static size_t change_random_slot(struct marked_block *slots, struct prng *prng, size_t largest_size) {
  struct marked_block *slot = &slots[prng_next_below(prng, SLOT_COUNT)];
  size_t size = (size_t)prng_next_below(prng, largest_size) + 1;
  unsigned char mark = (unsigned char)prng_next_below(prng, 256);
  uint64_t choice = prng_next_below(prng, 3);
  size_t wrong_count = 0;
  if (choice < 2) {
    wrong_count += empty_slot(slot);
  }
  if (choice > 0) {
    wrong_count += resize_slot(slot, size, mark);
  }
  return wrong_count;
}

/** {@inheritdoc} */
size_t run_random_calls(uint64_t seed, size_t step_count, size_t largest_size) {
  struct marked_block slots[SLOT_COUNT] = {{NULL, 0, 0}};
  struct prng *prng = prng_create(seed);
  if (prng == NULL) {
    return 1;
  }
  size_t wrong_count = 0;
  for (size_t step = 0; step < step_count; step++) {
    wrong_count += change_random_slot(slots, prng, largest_size);
  }
  for (size_t i = 0; i < SLOT_COUNT; i++) {
    wrong_count += empty_slot(&slots[i]);
  }
  prng_destroy(prng);
  return wrong_count;
}
