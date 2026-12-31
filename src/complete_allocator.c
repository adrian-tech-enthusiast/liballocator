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
 * @file complete_allocator.c
 * @brief The choice of a source: the one that the caller names, or the default. Each allocator with
 *   another one behind it asks here when it starts.
 */

#include <stdbool.h>
#include "complete_allocator.h"
#include "default_allocator.h"

/** {@inheritdoc} */
bool allocator_internal_is_complete(const struct allocator *allocator) {
  if (allocator == NULL) {
    return false;
  }
  return allocator->allocate != NULL && allocator->resize != NULL && allocator->release != NULL;
}

/** {@inheritdoc} */
struct allocator allocator_internal_without_functions(void) {
  struct allocator functions = {.allocate = NULL, .resize = NULL, .release = NULL, .context = NULL};
  return functions;
}

/**
 * Tell whether an allocator can stand behind another one, which hands its calls on. One
 * that stands behind itself would ask itself without end.
 *
 * @param const struct allocator *allocator
 *   The allocator, or NULL.
 * @param const struct allocator *front
 *   The one that hands its calls on.
 *
 * @return bool
 *   True when it can be used and isn't the one before it.
 */
static bool can_stand_behind(const struct allocator *allocator, const struct allocator *front) {
  if (!allocator_internal_is_complete(allocator)) {
    return false;
  }

  // The context alone doesn't tell: a program may have the front one as the first field of
  // a struct of its own, and both have the same address then.
  return allocator->allocate != front->allocate || allocator->context != front->context;
}

/** {@inheritdoc} */
const struct allocator* allocator_internal_source_or_default(const struct allocator *source, const struct allocator *front) {
  const struct allocator *chosen_source = source;
  if (source == NULL) {
    chosen_source = allocator_internal_default_source();
  }
  if (!can_stand_behind(chosen_source, front)) {
    return NULL;
  }
  return chosen_source;
}
