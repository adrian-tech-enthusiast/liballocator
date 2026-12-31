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
 * @file growing_lists.c
 * @brief No mistake: two lists that grow.
 */

#include <stdbool.h>
#include <stdlib.h>
#include <allocator.h>

/**
 * Let a list grow from nothing over its first block, and free it.
 *
 * @return bool
 *   False without memory.
 */
static bool grow_list(void) {
  struct allocator_list numbers;
  allocator_list_start(&numbers, sizeof(int));
  for (int i = 0; i < 17; i++) {
    int *place = allocator_list_add(&numbers);
    if (place == NULL) {
      allocator_list_free(&numbers);
      return false;
    }
    *place = i;
  }
  allocator_list_free(&numbers);
  return true;
}

/**
 * Do it right with two lists: no check may report anything here. The analyzer once took
 * the second one for a double free.
 *
 * @return int
 *   EXIT_SUCCESS, or EXIT_FAILURE without memory.
 */
int main(void) {
  bool is_first_right = grow_list();
  bool is_second_right = grow_list();
  return (is_first_right && is_second_right) ? EXIT_SUCCESS : EXIT_FAILURE;
}
