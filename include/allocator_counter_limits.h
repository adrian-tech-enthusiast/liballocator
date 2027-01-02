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
 * @file allocator_counter_limits.h
 * @brief Measure the memory that a program uses with a counter, and set limits for it.
 *
 * A counter that measures knows the bytes in use, and the most at any time. It keeps the size of
 * each block in a table beside the blocks, so it needs some memory of its source, and takes a
 * little longer for each call.
 *
 * - The numbers are those of the requests. What the source needs for itself isn't in them: the
 *   bytes that malloc() puts before a block, or the old block beside the new one while a new size
 *   moves it. The table isn't in them either.
 * - The limits are for a finished program too, not only for its tests: it can refuse a request
 *   cleanly before the system has no memory left.
 * - The bytes and the limits are right with several threads.
 */

#ifndef ALLOCATOR_COUNTER_LIMITS_H
#define ALLOCATOR_COUNTER_LIMITS_H

#include <stddef.h>
#include <stdint.h>
#include "allocator_counter.h"
#include "allocator_status_codes.h"
#include "allocator_type.h"

/**
 * No limit, for the two functions that set one.
 */
#define ALLOCATOR_NO_LIMIT SIZE_MAX

/**
 * Start a counter that measures in front of malloc(), and set it as the allocator of the program,
 * as allocator_counter_install() does with one that only counts.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 *
 * @return enum allocator_status
 *   ALLOCATOR_OK when it is set; the others as for allocator_counter_install().
 */
enum allocator_status allocator_counter_install_measuring(struct allocator_counter *counter);

/**
 * Start a counter as allocator_counter_start() does, once too, and let it know the size of each
 * block. A block that it didn't give itself isn't measured.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param const struct allocator *source
 *   Where the blocks come from, as for allocator_counter_start().
 *
 * @return enum allocator_status
 *   ALLOCATOR_OK when it is started; ALLOCATOR_BAD_ARGUMENT in the cases of
 *   allocator_counter_start().
 */
enum allocator_status allocator_counter_start_measuring(struct allocator_counter *counter, const struct allocator *source);

/**
 * Give the number of bytes in use, as the program asked for them.
 *
 * @param const struct allocator_counter *counter
 *   The counter.
 *
 * @return size_t
 *   The number of bytes; SIZE_MAX when the counter doesn't measure.
 */
size_t allocator_counter_bytes(const struct allocator_counter *counter);

/**
 * Give the peak: the most bytes that were in use at the same time since the start. A program that
 * does the same again works with this number as its limit.
 *
 * @param const struct allocator_counter *counter
 *   The counter.
 *
 * @return size_t
 *   The number of bytes; SIZE_MAX when the counter doesn't measure.
 */
size_t allocator_counter_peak(const struct allocator_counter *counter);

/**
 * Let a request fail from now on when it would take the bytes in use above a limit, as on a
 * machine with that much memory. A block that gets smaller is never refused for it, also when more
 * is in use already.
 *
 * @param struct allocator_counter *counter
 *   The counter, which measures.
 * @param size_t most_bytes
 *   The limit in bytes, or ALLOCATOR_NO_LIMIT. 0 is refused.
 *
 * @return enum allocator_status
 *   ALLOCATOR_OK when the limit is set. ALLOCATOR_BAD_ARGUMENT when it is 0, or when the counter
 *   doesn't measure: nothing changes then.
 */
enum allocator_status allocator_counter_limit_total(struct allocator_counter *counter, size_t most_bytes);

/**
 * Let a request for a larger block fail from now on, and give the smaller ones. So a test sees
 * what a program does when there is enough memory, but only in small pieces. A block that gets
 * smaller is refused too, when its new size is above the limit. A counter that doesn't measure can
 * do this as well.
 *
 * @param struct allocator_counter *counter
 *   The counter.
 * @param size_t most_bytes
 *   The size of the largest block that is given, in bytes, or ALLOCATOR_NO_LIMIT. 0 is refused.
 *
 * @return enum allocator_status
 *   ALLOCATOR_OK when the limit is set. ALLOCATOR_BAD_ARGUMENT when it is 0, or when the counter is
 *   NULL: nothing changes then.
 */
enum allocator_status allocator_counter_limit_block(struct allocator_counter *counter, size_t most_bytes);

#endif // ALLOCATOR_COUNTER_LIMITS_H
