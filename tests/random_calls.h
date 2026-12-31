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
 * @file random_calls.h
 * @brief Random calls to the chosen allocator.
 */

#ifndef RANDOM_CALLS_H
#define RANDOM_CALLS_H

#include <stddef.h>
#include <stdint.h>

/**
 * Allocate, resize and free by chance, and check every byte of every block.
 * Every block is freed at the end.
 *
 * @param uint64_t seed
 *   The seed. The same one makes the same calls.
 * @param size_t step_count
 *   How many times to change one of 40 blocks.
 * @param size_t largest_size
 *   The largest block, in bytes.
 *
 * @return size_t
 *   The number of bytes that were wrong, and of calls that gave no block.
 */
size_t run_random_calls(uint64_t seed, size_t step_count, size_t largest_size);

#endif // RANDOM_CALLS_H
