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
 * @file allocator_counter_started.h
 * @brief Whether a counter was started, for the library only.
 */

#ifndef ALLOCATOR_COUNTER_STARTED_H
#define ALLOCATOR_COUNTER_STARTED_H

#include <stdbool.h>
#include "../include/allocator_counter.h"

/**
 * Tell whether there is a counter that was started.
 *
 * @param const struct allocator_counter *counter
 *   The counter, or NULL.
 *
 * @return bool
 *   True when it has a source, which each start function gives it.
 */
bool allocator_internal_is_started_counter(const struct allocator_counter *counter);

#endif // ALLOCATOR_COUNTER_STARTED_H
