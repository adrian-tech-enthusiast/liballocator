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
 * @file allocator.c
 * @brief The calls of a program, and the one allocator that they all go to. A size that doesn't fit
 *   is refused here, so no allocator sees it.
 */

#include <errno.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "../include/allocator.h"
#include "../include/allocator_size.h"
#include "capacity.h"
#include "complete_allocator.h"
#include "default_allocator.h"

/**
 * What the program gave to allocator_set(). Without a function, it set none.
 *
 * It is written once, before the first block and the first thread, and only
 * read from then on.
 */
static struct allocator own_allocator = {.allocate = NULL, .resize = NULL, .release = NULL, .context = NULL};

/**
 * True from the first request or the first allocator on: no allocator can be set
 * any more.
 */
static atomic_bool is_closed = false;

/**
 * Give the allocator that is in use.
 *
 * @return const struct allocator*
 *   The program's own, or the default.
 */
static const struct allocator* current_allocator(void) {
  if (own_allocator.allocate != NULL) {
    return &own_allocator;
  }
  return allocator_internal_default();
}

/**
 * Tell whether a block of some bytes can be asked for. An empty one can't: C
 * lets malloc(0) give NULL on one system and a block on another. SIZE_MAX is
 * what allocator_size.h gives for a size that doesn't fit.
 *
 * @param size_t byte_count
 *   The size of the block.
 *
 * @return bool
 *   True when it can.
 */
static bool is_valid_size(size_t byte_count) {
  return byte_count != 0 && byte_count != SIZE_MAX;
}

/** {@inheritdoc} */
enum allocator_status allocator_set(const struct allocator *allocator) {
  if (!allocator_internal_is_complete(allocator)) {
    return ALLOCATOR_BAD_ARGUMENT;
  }

  // Only the first one to come closes it.
  bool was_closed = atomic_exchange(&is_closed, true);
  if (was_closed) {
    return ALLOCATOR_TOO_LATE;
  }
  own_allocator = *allocator;
  return ALLOCATOR_OK;
}

/** {@inheritdoc} */
void* allocator_allocate(size_t count, size_t size) {
  size_t byte_count = allocator_size_multiply(count, size);
  if (!is_valid_size(byte_count)) {
    return NULL;
  }

  // Look first, and write only once: with a write in every call, the threads
  // would take the same bytes of memory from one another each time.
  bool was_closed = atomic_load(&is_closed);
  if (!was_closed) {
    atomic_store(&is_closed, true);
  }

  const struct allocator *allocator = current_allocator();
  return allocator->allocate(byte_count, allocator->context);
}

/** {@inheritdoc} */
void* allocator_allocate_zeroed(size_t count, size_t size) {
  size_t byte_count = allocator_size_multiply(count, size);
  void *block = allocator_allocate(byte_count, 1);
  if (block == NULL) {
    return NULL;
  }
  memset(block, 0, byte_count);
  return block;
}

/** {@inheritdoc} */
void* allocator_resize(void *block, size_t count, size_t size) {
  if (block == NULL) {
    return allocator_allocate(count, size);
  }
  size_t byte_count = allocator_size_multiply(count, size);
  if (!is_valid_size(byte_count)) {
    return NULL;
  }
  const struct allocator *allocator = current_allocator();
  return allocator->resize(block, byte_count, allocator->context);
}

/**
 * Tell whether an array can grow.
 *
 * @param const void *block
 *   The array, or NULL.
 * @param size_t count
 *   The number of items in it.
 * @param const size_t *capacity
 *   How many items it has room for, or NULL.
 *
 * @return bool
 *   True when the three belong together. An array whose capacity is lost
 *   would get smaller.
 */
static bool is_growing_array(const void *block, size_t count, const size_t *capacity) {
  if (capacity == NULL) {
    return false;
  }
  if (block == NULL) {
    return *capacity == 0 && count == 0;
  }
  return *capacity != 0 && count <= *capacity;
}

/** {@inheritdoc} */
void* allocator_make_room(void *block, size_t count, size_t *capacity, size_t size) {
  if (size == 0 || !is_growing_array(block, count, capacity)) {
    return NULL;
  }
  if (count < *capacity) {
    return block;
  }
  size_t new_capacity = allocator_internal_next_capacity(*capacity);
  void *new_block = allocator_resize(block, new_capacity, size);
  if (new_block == NULL) {
    return NULL;
  }
  *capacity = new_capacity;
  return new_block;
}

/** {@inheritdoc} */
void allocator_free(void *block) {
  if (block == NULL) {
    return;
  }
  const struct allocator *allocator = current_allocator();

  // The allocator may change errno, and the caller may still need it.
  int error_number = errno;
  allocator->release(block, allocator->context);
  errno = error_number;
}
