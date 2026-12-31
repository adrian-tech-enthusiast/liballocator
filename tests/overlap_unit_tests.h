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
 * @file overlap_unit_tests.h
 * @brief The tests of two blocks that share memory.
 */

#ifndef OVERLAP_UNIT_TESTS_H
#define OVERLAP_UNIT_TESTS_H

/**
 * Test allocator_are_overlapping().
 *
 * @return int
 *   EXIT_SUCCESS when all tests pass; otherwise EXIT_FAILURE.
 */
int run_overlap_unit_tests(void);

#endif // OVERLAP_UNIT_TESTS_H
