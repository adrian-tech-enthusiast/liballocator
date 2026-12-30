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
 * @file allocator_counter_text.h
 * @brief The words for a run in both ways, for the files of the library.
 */

#ifndef ALLOCATOR_COUNTER_TEXT_H
#define ALLOCATOR_COUNTER_TEXT_H

#include <stddef.h>
#include "../include/allocator_counter.h"

/**
 * What the two ways to let the requests of a job fail have shown.
 */
struct counter_ways {

  /**
   * The report of the way in which each request failed alone.
   *
   * @var struct allocator_counter_report alone.
   */
  struct allocator_counter_report alone;

  /**
   * The report of the way in which each request failed with all after it.
   *
   * @var struct allocator_counter_report with_all_after.
   */
  struct allocator_counter_report with_all_after;

  /**
   * How often the job has to ask for memory.
   *
   * @var size_t request_count.
   */
  size_t request_count;
};

/**
 * Copy a text, and cut it when there is less room.
 *
 * @param const char *source
 *   The text.
 * @param char *text
 *   Receives the copy.
 * @param size_t size
 *   The number of bytes there, 1 or more.
 */
void allocator_internal_counter_copy_text(const char *source, char *text, size_t size);

/**
 * Tell whether both ways are what a test expects, and put them into words.
 *
 * @param const struct counter_ways *ways
 *   The two ways.
 * @param char *text
 *   Receives the words. They are cut when there is less room than ALLOCATOR_COUNTER_TEXT_SIZE.
 * @param size_t size
 *   The number of bytes there, 1 or more.
 *
 * @return int
 *   1 when both are; otherwise 0.
 */
int allocator_internal_counter_describe_ways(const struct counter_ways *ways, char *text, size_t size);

#endif // ALLOCATOR_COUNTER_TEXT_H
