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
 * @file allocator_unit_tests.h
 * @brief The tests of the four functions that give, resize and free blocks.
 */

#ifndef ALLOCATOR_UNIT_TESTS_H
#define ALLOCATOR_UNIT_TESTS_H

/**
 * Test the four functions of allocator.h for blocks, one call at a time.
 *
 * @param const char *allocator_name
 *   Where the blocks come from, for the lines of the checks.
 *
 * @return int
 *   EXIT_SUCCESS when every test passes; otherwise EXIT_FAILURE.
 */
int run_allocator_unit_tests(const char *allocator_name);

#endif // ALLOCATOR_UNIT_TESTS_H
