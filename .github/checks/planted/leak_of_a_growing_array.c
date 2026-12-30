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
 * @file leak_of_a_growing_array.c
 * @brief A planted mistake: an array that has grown is never freed.
 */

#include <stdlib.h>
#include <allocator.h>

/**
 * Forget to free an array that has grown.
 *
 * @return int
 *   EXIT_SUCCESS, or EXIT_FAILURE without memory.
 */
static int lose_array(void) {
  size_t capacity = 0;
  int *numbers = allocator_make_room(NULL, 0, &capacity, sizeof(int));
  if (numbers == NULL) {
    return EXIT_FAILURE;
  }
  numbers[0] = 1;
  return EXIT_SUCCESS;
}

/**
 * Lose one array.
 *
 * @return int
 *   What lose_array() gives.
 */
int main(void) {
  return lose_array();
}
