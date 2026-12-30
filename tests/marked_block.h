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
 * @file marked_block.h
 * @brief A block whose bytes all hold the same value, so that a test sees each one that
 *   gets lost.
 */

#ifndef MARKED_BLOCK_H
#define MARKED_BLOCK_H

#include <stddef.h>

/**
 * A block, and what every byte of it has to be.
 */
struct marked_block {

  /**
   * The block, or NULL while there is none.
   *
   * @var unsigned char *bytes.
   */
  unsigned char *bytes;

  /**
   * Its size in bytes; 0 while there is none.
   *
   * @var size_t size.
   */
  size_t size;

  /**
   * What each byte holds.
   *
   * @var unsigned char mark.
   */
  unsigned char mark;
};

/**
 * Count the bytes of a block that are not what they have to be.
 *
 * @param const struct marked_block *block
 *   The block.
 *
 * @return size_t
 *   The number of wrong bytes; 0 without a block.
 */
size_t count_wrong_bytes(const struct marked_block *block);

/**
 * Take over what an allocator gave: look at the bytes that a resized block had to keep,
 * and then fill it to its last byte.
 *
 * @param struct marked_block *block
 *   The block as it was before, with or without bytes.
 * @param unsigned char *bytes
 *   Where it is now.
 * @param size_t size
 *   Its new size in bytes.
 * @param unsigned char mark
 *   What each byte holds from now on.
 *
 * @return size_t
 *   The number of bytes that got lost; 0 for a new block.
 */
size_t renew_marked_block(struct marked_block *block, unsigned char *bytes, size_t size, unsigned char mark);

#endif // MARKED_BLOCK_H
