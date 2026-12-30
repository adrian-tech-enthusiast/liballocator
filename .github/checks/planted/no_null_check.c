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
 * @file no_null_check.c
 * @brief A planted mistake: nobody looks whether there is a block.
 */

#include <stdlib.h>
#include <allocator.h>

/**
 * Use a block without a look whether there is one.
 *
 * @return int
 *   EXIT_SUCCESS, or EXIT_FAILURE without a block.
 */
int main(void) {
  int *numbers = allocator_allocate(4, sizeof(int));
  numbers[0] = 1;
  int result = numbers[0];
  allocator_free(numbers);
  return (result == 1) ? EXIT_SUCCESS : EXIT_FAILURE;
}
