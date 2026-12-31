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
 * @file chosen_allocator.c
 * @brief C's own functions as an allocator, and one that hands each call on.
 */

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include "chosen_allocator.h"

/**
 * Allocate a block with malloc().
 *
 * @param size_t size
 *   The size in bytes.
 * @param void *context
 *   Not used.
 *
 * @return void*
 *   The block, or NULL.
 */
static void* allocate_plainly(size_t size, void *context) {
  (void)context;
  return malloc(size);
}

/**
 * Give a block another size with realloc().
 *
 * @param void *block
 *   The block.
 * @param size_t size
 *   The new size in bytes.
 * @param void *context
 *   Not used.
 *
 * @return void*
 *   The block, or NULL.
 */
static void* resize_plainly(void *block, size_t size, void *context) {
  (void)context;
  return realloc(block, size);
}

/**
 * Free a block with free().
 *
 * @param void *block
 *   The block.
 * @param void *context
 *   Not used.
 */
static void free_plainly(void *block, void *context) {
  (void)context;
  free(block);
}

/**
 * C's own functions.
 */
static const struct allocator plain = {allocate_plainly, resize_plainly, free_plainly, NULL};

/**
 * Where the blocks come from.
 */
static struct allocator choice = {allocate_plainly, resize_plainly, free_plainly, NULL};

/**
 * Hand a request for a block on.
 *
 * @param size_t size
 *   The size in bytes.
 * @param void *context
 *   The chosen allocator.
 *
 * @return void*
 *   The block, or NULL.
 */
static void* hand_on_allocate(size_t size, void *context) {
  const struct allocator *chosen = context;
  return chosen->allocate(size, chosen->context);
}

/**
 * Hand a request for another size on.
 *
 * @param void *block
 *   The block.
 * @param size_t size
 *   The new size in bytes.
 * @param void *context
 *   The chosen allocator.
 *
 * @return void*
 *   The block, or NULL.
 */
static void* hand_on_resize(void *block, size_t size, void *context) {
  const struct allocator *chosen = context;
  return chosen->resize(block, size, chosen->context);
}

/**
 * Hand a block on that is to be freed.
 *
 * @param void *block
 *   The block.
 * @param void *context
 *   The chosen allocator.
 */
static void hand_on_free(void *block, void *context) {
  const struct allocator *chosen = context;
  chosen->release(block, chosen->context);
}

/**
 * The allocator that hands on. It finds the chosen one through its context, so
 * every test notices when the library gives it another one.
 */
static const struct allocator handing_on = {hand_on_allocate, hand_on_resize, hand_on_free, &choice};

/** {@inheritdoc} */
const struct allocator* chosen_allocator(void) {
  return &handing_on;
}

/** {@inheritdoc} */
const struct allocator* plain_allocator(void) {
  return &plain;
}

/** {@inheritdoc} */
void choose_allocator(const struct allocator *allocator) {
  choice = (allocator != NULL) ? *allocator : plain;
}

/** {@inheritdoc} */
bool start_plain_counter(struct allocator_counter *counter, struct allocator *functions_out) {
  memset(counter, 0, sizeof(*counter));
  enum allocator_status status = allocator_counter_start(counter, &plain);
  *functions_out = (status == ALLOCATOR_OK) ? allocator_counter_functions(counter) : plain;
  return status == ALLOCATOR_OK;
}
