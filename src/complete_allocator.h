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
 * @file complete_allocator.h
 * @brief Whether an allocator can be used, for the sources of both libraries.
 */

#ifndef COMPLETE_ALLOCATOR_H
#define COMPLETE_ALLOCATOR_H

#include <stdbool.h>
#include <stddef.h>
#include "../include/allocator_type.h"

/**
 * Tell whether an allocator can be used.
 *
 * @param const struct allocator *allocator
 *   The allocator, or NULL.
 *
 * @return bool
 *   True when it is there and has all three functions.
 */
static inline bool allocator_internal_is_complete(const struct allocator *allocator) {
  if (allocator == NULL) {
    return false;
  }
  return allocator->allocate != NULL && allocator->resize != NULL && allocator->release != NULL;
}

/**
 * Give an allocator that can't be used, for a call with NULL in place of one.
 *
 * @return struct allocator
 *   The allocator, without a function.
 */
static inline struct allocator allocator_internal_without_functions(void) {
  struct allocator functions = {.allocate = NULL, .resize = NULL, .release = NULL, .context = NULL};
  return functions;
}

#endif // COMPLETE_ALLOCATOR_H
