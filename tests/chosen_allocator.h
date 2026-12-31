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
 * @file chosen_allocator.h
 * @brief The allocator of the test program, behind which each test chooses its own.
 */

#ifndef CHOSEN_ALLOCATOR_H
#define CHOSEN_ALLOCATOR_H

#include <stdbool.h>
#include "../include/allocator.h"
#include "../include/allocator_counter.h"

/**
 * Give the allocator that the test program sets, once, at its start. It hands
 * each call on to the one that a test has chosen. So one program tests several.
 *
 * @return const struct allocator*
 *   The allocator.
 */
const struct allocator* chosen_allocator(void);

/**
 * Give C's own three functions as an allocator. The test program calls them
 * itself, so its tests also run with a library that was built without malloc().
 *
 * @return const struct allocator*
 *   The allocator.
 */
const struct allocator* plain_allocator(void);

/**
 * Choose where the blocks come from. Every block of the last one has to be
 * freed before.
 *
 * @param const struct allocator *allocator
 *   The allocator, which is copied, or NULL for plain_allocator().
 */
void choose_allocator(const struct allocator *allocator);

/**
 * Start a counter on C's own functions.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param struct allocator *functions_out
 *   Receives the counter as an allocator. When it doesn't start, these are C's own
 *   functions, and the counter says 0 to every question: so the test goes on to its end,
 *   and shows what is wrong.
 *
 * @return bool
 *   True when it started.
 */
bool start_plain_counter(struct allocator_counter *counter, struct allocator *functions_out);

#endif // CHOSEN_ALLOCATOR_H
