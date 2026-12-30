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
 * @file apart_unit_tests.h
 * @brief The tests of lists of blocks, of which a function writes some.
 */

#ifndef APART_UNIT_TESTS_H
#define APART_UNIT_TESTS_H

/**
 * Test allocator_blocks_are_apart().
 *
 * @return int
 *   EXIT_SUCCESS when all tests pass; otherwise EXIT_FAILURE.
 */
int run_apart_unit_tests(void);

#endif // APART_UNIT_TESTS_H
