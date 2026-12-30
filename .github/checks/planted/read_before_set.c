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
 * @file read_before_set.c
 * @brief A planted mistake: a number is read before anybody set it.
 */

#include <stdlib.h>
#include <allocator.h>

/**
 * Read a number that nobody set.
 *
 * @return int
 *   EXIT_SUCCESS, or EXIT_FAILURE without a block or for one number.
 */
int main(void) {
  int *numbers = allocator_allocate(4, sizeof(int));
  if (numbers == NULL) {
    return EXIT_FAILURE;
  }
  numbers[0] = 1;
  int result = numbers[2];
  allocator_free(numbers);
  if (result == 1234567) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
