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
 * @file arena_calls.h
 * @brief Random calls in arenas that are just as large as they need.
 */

#ifndef ARENA_CALLS_H
#define ARENA_CALLS_H

#include <stddef.h>

/**
 * Make random calls in a large arena, and again in arrays of exactly the size that it
 * names, at each of 16 addresses.
 *
 * @return size_t
 *   The number of bytes that were wrong, and of blocks that weren't there.
 */
size_t run_arena_calls(void);

#endif // ARENA_CALLS_H
