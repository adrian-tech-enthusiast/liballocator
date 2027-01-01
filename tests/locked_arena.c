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
 * @file locked_arena.c
 * @brief An arena with a lock around it, for a program with several threads.
 */

#include <stddef.h>
#include <threads.h>
#include "locked_arena.h"

/**
 * Allocate a block while no other thread is in the arena.
 *
 * @param size_t size
 *   The size in bytes.
 * @param void *context
 *   The arena with its lock.
 *
 * @return void*
 *   The block, or NULL. NULL also when the lock can't be taken.
 */
static void* allocate_locked(size_t size, void *context) {
  struct locked_arena *locked = context;
  int status = mtx_lock(&locked->lock);
  if (status != thrd_success) {
    return NULL;
  }
  void *block = locked->arena.allocate(size, locked->arena.context);

  // This thread has the lock, so it can give it back.
  (void)mtx_unlock(&locked->lock);
  return block;
}

/**
 * Give a block another size while no other thread is in the arena.
 *
 * @param void *block
 *   The block.
 * @param size_t size
 *   The new size in bytes.
 * @param void *context
 *   The arena with its lock.
 *
 * @return void*
 *   The block, or NULL. NULL also when the lock can't be taken.
 */
static void* resize_locked(void *block, size_t size, void *context) {
  struct locked_arena *locked = context;
  int status = mtx_lock(&locked->lock);
  if (status != thrd_success) {
    return NULL;
  }
  void *new_block = locked->arena.resize(block, size, locked->arena.context);

  // This thread has the lock, so it can give it back.
  (void)mtx_unlock(&locked->lock);
  return new_block;
}

/**
 * Free a block while no other thread is in the arena.
 *
 * @param void *block
 *   The block.
 * @param void *context
 *   The arena with its lock.
 */
static void free_locked(void *block, void *context) {
  struct locked_arena *locked = context;

  // Without the lock, the block stays: a lost block is better than a broken array.
  int status = mtx_lock(&locked->lock);
  if (status != thrd_success) {
    return;
  }
  locked->arena.release(block, locked->arena.context);

  // This thread has the lock, so it can give it back.
  (void)mtx_unlock(&locked->lock);
}

/** {@inheritdoc} */
struct allocator locked_arena_functions(struct locked_arena *locked) {
  struct allocator functions = {allocate_locked, resize_locked, free_locked, locked};
  return functions;
}
