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
 * @file no_mistake.c
 * @brief No mistake: one block with two sizes.
 */

#include <stdlib.h>
#include <allocator.h>

/**
 * Do it right: no check may report anything here.
 *
 * @return int
 *   EXIT_SUCCESS, or EXIT_FAILURE without a block.
 */
int main(void) {
  int *numbers = allocator_allocate(4, sizeof(int));
  if (numbers == NULL) {
    return EXIT_FAILURE;
  }
  numbers[3] = 1;
  int *more_numbers = allocator_resize(numbers, 400, sizeof(int));
  if (more_numbers == NULL) {
    allocator_free(numbers);
    return EXIT_FAILURE;
  }
  more_numbers[399] = more_numbers[3];
  int result = more_numbers[399];
  allocator_free(more_numbers);
  return (result == 1) ? EXIT_SUCCESS : EXIT_FAILURE;
}
