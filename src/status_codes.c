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
 * @file status_codes.c
 * @brief One sentence for each answer of the library.
 */

#include "../include/allocator_status_codes.h"

/** {@inheritdoc} */
const char* allocator_status_text(enum allocator_status status) {
  switch (status) {
    case ALLOCATOR_OK:
      return "It worked.";
    case ALLOCATOR_BAD_ARGUMENT:
      return "The call is wrong: a pointer is NULL, a number is out of its range, or an allocator lacks a function.";
    case ALLOCATOR_NO_MEMORY:
      return "There is not enough memory.";
    case ALLOCATOR_TOO_LARGE:
      return "An array is larger than any memory: its count is too large, or its size doesn't fit into a size_t.";
    case ALLOCATOR_TOO_LATE:
      return "The allocator was chosen before, or has given a block already.";
    default:
      return "This number is no status of liballocator.";
  }
}
