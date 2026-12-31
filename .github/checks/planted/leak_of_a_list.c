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
 * @file leak_of_a_list.c
 * @brief A planted mistake: a list that has grown is never freed.
 */

#include <stdlib.h>
#include <allocator.h>

/**
 * Forget to free a list that has an item.
 *
 * @return int
 *   EXIT_SUCCESS, or EXIT_FAILURE without memory.
 */
static int lose_list(void) {
  struct allocator_list numbers;
  allocator_list_start(&numbers, sizeof(int));
  int *place = allocator_list_add(&numbers);
  if (place == NULL) {
    return EXIT_FAILURE;
  }
  *place = 1;
  return EXIT_SUCCESS;
}

/**
 * Lose one list.
 *
 * @return int
 *   What lose_list() gives.
 */
int main(void) {
  return lose_list();
}
