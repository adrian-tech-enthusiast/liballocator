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
 * @file busy_source.h
 * @brief A source during whose calls another thread is at work.
 */

#ifndef BUSY_SOURCE_H
#define BUSY_SOURCE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "../include/allocator_type.h"

/**
 * The most blocks that the other thread asks for.
 */
#define BUSY_BLOCK_COUNT 40

/**
 * A source during whose calls another thread is at work: before it answers, it asks
 * the allocator in front of it for blocks. So a test has the two threads in the same
 * order each time, and needs only one.
 */
struct busy_source {

  /**
   * Where the blocks come from.
   *
   * @var struct allocator source.
   */
  struct allocator source;

  /**
   * The allocator in front, which the other thread uses.
   *
   * @var struct allocator front.
   */
  struct allocator front;

  /**
   * The size of the block that the test itself asked for last, in bytes. A new size keeps
   * its bytes.
   *
   * @var size_t block_size.
   */
  size_t block_size;

  /**
   * How many blocks the other thread asks for during the next call. 0 when it does
   * nothing.
   *
   * @var size_t asked_count.
   */
  size_t asked_count;

  /**
   * Their size in bytes.
   *
   * @var size_t asked_size.
   */
  size_t asked_size;

  /**
   * True when the other thread frees each of its blocks at once.
   *
   * @var bool is_giving_back.
   */
  bool is_giving_back;

  /**
   * True when the other thread works right after a free; false when it works before it.
   *
   * @var bool is_late.
   */
  bool is_late;

  /**
   * True when the next new size has to fail.
   *
   * @var bool is_refusing.
   */
  bool is_refusing;

  /**
   * What the other thread got: its blocks, or NULL. Those that it freed are NULL too.
   *
   * @var void *blocks[BUSY_BLOCK_COUNT].
   */
  void *blocks[BUSY_BLOCK_COUNT];

  /**
   * The address of the last block that it got, also after it freed the block.
   *
   * @var uintptr_t last_address.
   */
  uintptr_t last_address;
};

/**
 * Start a busy source, in which nobody is at work.
 *
 * @param struct busy_source *busy
 *   The source.
 * @param const struct allocator *source
 *   Where the blocks come from, which is copied.
 *
 * @return struct allocator
 *   The source as an allocator. A new size always moves the block, and the old one is
 *   freed before the other thread is at work.
 */
struct allocator start_busy_source(struct busy_source *busy, const struct allocator *source);

/**
 * Free the blocks that the other thread still has.
 *
 * @param struct busy_source *busy
 *   The source.
 *
 * @return size_t
 *   How many there were.
 */
size_t free_busy_blocks(struct busy_source *busy);

#endif // BUSY_SOURCE_H
