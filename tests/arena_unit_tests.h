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
 * @file arena_unit_tests.h
 * @brief The tests of the arena.
 */

#ifndef ARENA_UNIT_TESTS_H
#define ARENA_UNIT_TESTS_H

#include <stddef.h>

/**
 * Test where the arena puts its blocks, what it refuses, and what it counts.
 *
 * @return size_t
 *   The number of failed checks.
 */
size_t run_arena_unit_tests(void);

#endif // ARENA_UNIT_TESTS_H
