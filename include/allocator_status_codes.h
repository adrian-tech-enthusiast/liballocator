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
 * @file allocator_status_codes.h
 * @brief Everything that a call of this library can answer, and a sentence for each answer.
 *
 * A function that gives a block isn't among them, such as allocator_allocate(): it gives NULL
 * when it can't.
 */

#ifndef ALLOCATOR_STATUS_CODES_H
#define ALLOCATOR_STATUS_CODES_H

/**
 * How a call ended. After every answer but the first one, nothing has changed, unless the function
 * says otherwise.
 */
enum allocator_status {

  /**
   * It worked.
   */
  ALLOCATOR_OK = 0,

  /**
   * The call is wrong: a pointer is NULL, a number is out of its range, or an allocator lacks one
   * of its functions or would ask itself without end.
   */
  ALLOCATOR_BAD_ARGUMENT = 1,

  /**
   * There is not enough memory.
   */
  ALLOCATOR_NO_MEMORY = 2,

  /**
   * An array is larger than any memory: its count is too large, as one is that went below 0, or its
   * size doesn't fit into a size_t. So another try or more memory doesn't help.
   */
  ALLOCATOR_TOO_LARGE = 3,

  /**
   * The choice was made before: another allocator is set, or a block was asked for already. The
   * call belongs further to the start of the program.
   */
  ALLOCATOR_TOO_LATE = 4,
};

/**
 * Give the sentence for a status, for a message of the program.
 *
 * @param enum allocator_status status
 *   The status.
 *
 * @return const char*
 *   The sentence, in English and with its point. It stays as long as the program. A number that
 *   is no status has a sentence too, and never gives NULL.
 */
const char* allocator_status_text(enum allocator_status status);

#endif // ALLOCATOR_STATUS_CODES_H
