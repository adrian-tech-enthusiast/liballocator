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

#include <stddef.h>
#include "../include/allocator_status_codes.h"

/**
 * The sentences, each at the number of its status.
 */
static const char *const status_texts[] = {
  [ALLOCATOR_OK] = "It worked.",
  [ALLOCATOR_BAD_ARGUMENT] = "The call is wrong: a pointer is NULL, a number is out of its range, or an allocator lacks a function.",
  [ALLOCATOR_NO_MEMORY] = "There is not enough memory.",
  [ALLOCATOR_TOO_LARGE] = "The size doesn't fit into a size_t.",
  [ALLOCATOR_TOO_LATE] = "The allocator was chosen before, or has given a block already.",
};

/** {@inheritdoc} */
const char* allocator_status_text(enum allocator_status status) {
  size_t text_count = sizeof(status_texts) / sizeof(status_texts[0]);
  size_t index = (size_t)status;
  if (index >= text_count) {
    return "This number is no status of liballocator.";
  }
  return status_texts[index];
}
