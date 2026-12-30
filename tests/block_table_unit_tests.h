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
 * @file block_table_unit_tests.h
 * @brief The tests of the table that knows the size of each block.
 */

#ifndef BLOCK_TABLE_UNIT_TESTS_H
#define BLOCK_TABLE_UNIT_TESTS_H

/**
 * Test the table of blocks: by chance, without memory, and with other threads.
 *
 * @return int
 *   EXIT_SUCCESS when every test passes; otherwise EXIT_FAILURE.
 */
int run_block_table_unit_tests(void);

#endif // BLOCK_TABLE_UNIT_TESTS_H
