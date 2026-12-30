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
 * @file alignment.c
 * @brief The first place in an array of the program where a block may start. The arena and the pool
 *   ask for it.
 */

#include <stdint.h>
#include "alignment.h"

/** {@inheritdoc} */
size_t allocator_internal_skipped_size(const void *memory) {
  size_t unaligned_size = (uintptr_t)memory % ALLOCATOR_ALIGNMENT;
  return (ALLOCATOR_ALIGNMENT - unaligned_size) % ALLOCATOR_ALIGNMENT;
}
