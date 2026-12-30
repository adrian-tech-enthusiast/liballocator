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
 * @file thread_calls.h
 * @brief The same random calls, on eight threads at once and on one after the other.
 */

#ifndef THREAD_CALLS_H
#define THREAD_CALLS_H

#include <stddef.h>
#include "../include/allocator_type.h"

/**
 * The number of threads.
 */
#define THREAD_COUNT 8

/**
 * Make random calls on eight threads at once. The program has set chosen_allocator().
 *
 * @param const struct allocator *functions
 *   Where the blocks come from.
 *
 * @return size_t
 *   The number of bytes that were wrong, of calls that gave no block, and of
 *   threads that didn't start.
 */
size_t run_thread_calls(const struct allocator *functions);

/**
 * Make the same calls on one thread, one after the other.
 *
 * @param const struct allocator *functions
 *   Where the blocks come from.
 *
 * @return size_t
 *   The number of bytes that were wrong, and of calls that gave no block.
 */
size_t run_calls_in_turn(const struct allocator *functions);

#endif // THREAD_CALLS_H
