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
 * @file growing_arrays.c
 * @brief No mistake: two arrays that grow.
 */

#include <stdlib.h>
#include <allocator.h>

/**
 * Let an array grow from nothing, and free it.
 *
 * @return int
 *   0, or 1 without memory.
 */
static int grow_array(void) {
  size_t capacity = 0;
  int *numbers = allocator_make_room(NULL, 0, &capacity, sizeof(int));
  if (numbers == NULL) {
    return 1;
  }
  numbers[0] = 1;
  int *more_numbers = allocator_make_room(numbers, capacity, &capacity, sizeof(int));
  if (more_numbers == NULL) {
    allocator_free(numbers);
    return 1;
  }
  allocator_free(more_numbers);
  return 0;
}

/**
 * Do it right with two arrays: no check may report anything here. The analyzer once took
 * the second one for a double free.
 *
 * @return int
 *   EXIT_SUCCESS, or EXIT_FAILURE without memory.
 */
int main(void) {
  int first_status = grow_array();
  int second_status = grow_array();
  return (first_status + second_status == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
