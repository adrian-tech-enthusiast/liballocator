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
 * @file pool_calls.h
 * @brief Random calls in three pools behind each other.
 */

#ifndef POOL_CALLS_H
#define POOL_CALLS_H

#include <stddef.h>
#include <stdint.h>

/**
 * Allocate, resize and free by chance in three pools behind each other, and compare
 * each answer with a list of the owners: which pool has to give the block, that
 * nobody else owns it, and that it keeps its bytes. Everything is freed at the end.
 *
 * @param uint64_t seed
 *   The seed. The same one makes the same calls.
 * @param size_t step_count
 *   How many calls to make.
 *
 * @return size_t
 *   The number of answers and bytes that were wrong.
 */
size_t run_pool_calls(uint64_t seed, size_t step_count);

#endif // POOL_CALLS_H
