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
 * @file number_list_unit_tests.h
 * @brief The tests of the list of numbers.
 */

#ifndef NUMBER_LIST_UNIT_TESTS_H
#define NUMBER_LIST_UNIT_TESTS_H

#include <stddef.h>

/**
 * Test the list of numbers that the stress allocator writes down.
 *
 * @return size_t
 *   The number of failed checks.
 */
size_t run_number_list_unit_tests(void);

#endif // NUMBER_LIST_UNIT_TESTS_H
