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
 * @file busy_source.c
 * @brief A source during whose calls another thread is at work.
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "busy_source.h"

/**
 * Let the other thread ask for its blocks, once.
 *
 * @param struct busy_source *busy
 *   The source.
 */
static void let_other_thread_work(struct busy_source *busy) {
  size_t asked_count = busy->asked_count;
  size_t block_size = busy->block_size;
  busy->asked_count = 0;
  for (size_t i = 0; i < asked_count; i++) {
    busy->blocks[i] = busy->front.allocate(busy->asked_size, busy->front.context);
    busy->last_address = (uintptr_t)busy->blocks[i];
    if (busy->is_giving_back && busy->blocks[i] != NULL) {
      busy->front.release(busy->blocks[i], busy->front.context);
      busy->blocks[i] = NULL;
    }
  }

  // Its blocks came through this source too.
  busy->block_size = block_size;
}

/**
 * Allocate a block after the other thread's work.
 *
 * @param size_t size
 *   The size in bytes.
 * @param void *context
 *   The struct busy_source.
 *
 * @return void*
 *   The block, or NULL.
 */
static void* allocate_busily(size_t size, void *context) {
  struct busy_source *busy = context;
  let_other_thread_work(busy);
  busy->block_size = size;
  return busy->source.allocate(size, busy->source.context);
}

/**
 * Give a block another size. The other thread works at the moment when the old block
 * is freed, and before anybody knows that.
 *
 * @param void *block
 *   The block that the test asked for last.
 * @param size_t size
 *   The new size in bytes.
 * @param void *context
 *   The struct busy_source.
 *
 * @return void*
 *   The new block, or NULL.
 */
static void* resize_busily(void *block, size_t size, void *context) {
  struct busy_source *busy = context;
  if (busy->is_refusing) {
    busy->is_refusing = false;
    let_other_thread_work(busy);
    return NULL;
  }
  void *new_block = busy->source.allocate(size, busy->source.context);
  if (new_block == NULL) {
    return NULL;
  }
  size_t kept_size = (size < busy->block_size) ? size : busy->block_size;
  memcpy(new_block, block, kept_size);
  busy->block_size = size;
  busy->source.release(block, busy->source.context);
  let_other_thread_work(busy);
  return new_block;
}

/**
 * Free a block. The other thread works before that or after it, but in both cases
 * before anybody knows that the block is free.
 *
 * @param void *block
 *   The block.
 * @param void *context
 *   The struct busy_source.
 */
static void free_busily(void *block, void *context) {
  struct busy_source *busy = context;
  if (!busy->is_late) {
    let_other_thread_work(busy);
  }
  busy->source.release(block, busy->source.context);
  let_other_thread_work(busy);
}

/** {@inheritdoc} */
struct allocator start_busy_source(struct busy_source *busy, const struct allocator *source) {
  memset(busy, 0, sizeof(*busy));
  busy->source = *source;
  struct allocator functions = {allocate_busily, resize_busily, free_busily, busy};
  return functions;
}

/** {@inheritdoc} */
size_t free_busy_blocks(struct busy_source *busy) {
  size_t freed_count = 0;
  for (size_t i = 0; i < BUSY_BLOCK_COUNT; i++) {
    if (busy->blocks[i] != NULL) {
      busy->front.release(busy->blocks[i], busy->front.context);
      busy->blocks[i] = NULL;
      freed_count++;
    }
  }
  return freed_count;
}
