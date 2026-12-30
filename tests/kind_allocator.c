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
 * @file kind_allocator.c
 * @brief An allocator that hides every mistake.
 */

#include <stddef.h>
#include <string.h>
#include "kind_allocator.h"

/**
 * The blocks, the bytes for each one, and the unused ones before it.
 */
#define BLOCK_COUNT 32
#define ROOM 4096
#define ROOM_BEFORE 64
#define LARGEST_SIZE 4000

/**
 * The room for all blocks.
 */
static _Alignas(max_align_t) unsigned char memory[BLOCK_COUNT * ROOM];

/**
 * How many blocks were given.
 */
static size_t given_count = 0;

/**
 * Give the next block.
 *
 * @param size_t size
 *   The size in bytes.
 * @param void *context
 *   Not used.
 *
 * @return void*
 *   The block, or NULL when it is too large or when all are given.
 */
static void* allocate_kindly(size_t size, void *context) {
  (void)context;
  if (size > LARGEST_SIZE || given_count == BLOCK_COUNT) {
    return NULL;
  }
  unsigned char *room = memory + given_count * ROOM;
  given_count++;
  return room + ROOM_BEFORE;
}

/**
 * Give a block another size, where it is.
 *
 * @param void *block
 *   The block.
 * @param size_t size
 *   The new size in bytes.
 * @param void *context
 *   Not used.
 *
 * @return void*
 *   The block, or NULL when it gets too large.
 */
static void* resize_kindly(void *block, size_t size, void *context) {
  (void)context;
  if (size > LARGEST_SIZE) {
    return NULL;
  }
  return block;
}

/**
 * Do nothing, whatever it is.
 *
 * @param void *block
 *   The block.
 * @param void *context
 *   Not used.
 */
static void free_kindly(void *block, void *context) {
  (void)block;
  (void)context;
}

/** {@inheritdoc} */
struct allocator start_kind_allocator(void) {
  struct allocator functions = {allocate_kindly, resize_kindly, free_kindly, NULL};
  memset(memory, 0, sizeof(memory));
  given_count = 0;
  return functions;
}
