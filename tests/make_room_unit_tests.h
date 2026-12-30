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
 * @file make_room_unit_tests.h
 * @brief The tests for allocator_make_room().
 */

#ifndef MAKE_ROOM_UNIT_TESTS_H
#define MAKE_ROOM_UNIT_TESTS_H

/**
 * Let arrays grow, and hand in arrays that can't.
 *
 * @return int
 *   EXIT_SUCCESS when all tests pass; otherwise EXIT_FAILURE.
 */
int run_make_room_unit_tests(void);

#endif // MAKE_ROOM_UNIT_TESTS_H
