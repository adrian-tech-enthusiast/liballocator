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
 * @file allocator_overlap.c
 * @brief Tell whether blocks of memory share a byte.
 */

#include <stdbool.h>
#include <stdint.h>
#include "../include/allocator_overlap.h"

/**
 * Tell whether an address is that of a byte of a block.
 *
 * @param const void *block
 *   The block.
 * @param size_t size
 *   Its bytes.
 * @param const void *address
 *   The address.
 *
 * @return bool
 *   True when it is.
 */
static bool block_holds_address(const void *block, size_t size, const void *address) {
  // For an address below the block, the difference goes round to a very large number.
  uintptr_t distance = (uintptr_t)address - (uintptr_t)block;
  return distance < size;
}

/**
 * Tell whether two blocks share a byte.
 *
 * @param const struct allocator_block *first
 *   The one block.
 * @param const struct allocator_block *second
 *   The other one.
 *
 * @return bool
 *   True when they do.
 */
static bool blocks_share_byte(const struct allocator_block *first, const struct allocator_block *second) {
  if (first->start == NULL || second->start == NULL) {
    return false;
  }
  if (first->size == 0 || second->size == 0) {
    return false;
  }

  // When they share a byte, the one that begins later begins inside the other.
  return block_holds_address(first->start, first->size, second->start) || block_holds_address(second->start, second->size, first->start);
}

/** {@inheritdoc} */
bool allocator_are_overlapping(const void *first, size_t first_size, const void *second, size_t second_size) {
  const struct allocator_block first_block = {.start = first, .size = first_size};
  const struct allocator_block second_block = {.start = second, .size = second_size};
  return blocks_share_byte(&first_block, &second_block);
}

/**
 * Tell whether a block is apart from those before it in its list.
 *
 * @param const struct allocator_block *blocks
 *   The list.
 * @param size_t index
 *   The place of the block.
 *
 * @return bool
 *   True when it shares no byte with one of them, or when both of the two are only read.
 */
static bool is_apart_from_earlier(const struct allocator_block *blocks, size_t index) {
  const struct allocator_block *block = &blocks[index];
  for (size_t i = 0; i < index; i++) {
    bool is_one_written = block->is_written || blocks[i].is_written;
    if (is_one_written && blocks_share_byte(block, &blocks[i])) {
      return false;
    }
  }
  return true;
}

/** {@inheritdoc} */
bool allocator_are_apart(const struct allocator_block *blocks, size_t count) {
  if (blocks == NULL) {
    return count == 0;
  }
  for (size_t i = 1; i < count; i++) {
    if (!is_apart_from_earlier(blocks, i)) {
      return false;
    }
  }
  return true;
}
