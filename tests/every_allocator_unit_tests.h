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
 * @file every_allocator_unit_tests.h
 * @brief The same tests on every allocator of the library.
 */

#ifndef EVERY_ALLOCATOR_UNIT_TESTS_H
#define EVERY_ALLOCATOR_UNIT_TESTS_H

#include <stddef.h>

/**
 * Run the tests of the four functions, and random calls, on each allocator: malloc(), the
 * counter, the strict and the stress allocator, the arena, a counter and a strict allocator
 * on an arena, and three pools.
 *
 * @return size_t
 *   The number of failed checks.
 */
size_t run_every_allocator_unit_tests(void);

#endif // EVERY_ALLOCATOR_UNIT_TESTS_H
