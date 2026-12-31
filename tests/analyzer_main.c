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
 * @file analyzer_main.c
 * @brief A program that uses each function of allocator_analyzer.h.
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "../include/allocator_analyzer.h"

/**
 * Ask for an array that is larger than any memory.
 *
 * @return int
 *   EXIT_SUCCESS when it is refused; otherwise EXIT_FAILURE.
 */
static int test_huge_list(void) {
  size_t capacity = 0;
#ifndef __SANITIZE_ADDRESS__ // It ends a program that asks for so much.
  void *list = allocator_make_room(NULL, 0, &capacity, SIZE_MAX / 32);
  if (list != NULL) {
    printf("There is an array at %p.\n", list); // Without a use, gcc leaves the request out.
    allocator_free(list);
    return EXIT_FAILURE;
  }
#endif
  printf("%zu\n", capacity);
  return EXIT_SUCCESS;
}

/**
 * Let an array grow.
 *
 * @return int
 *   EXIT_SUCCESS when it had room for its items; otherwise EXIT_FAILURE.
 */
static int test_list(void) {
  size_t capacity = 0;
  int *list = allocator_make_room(NULL, 0, &capacity, sizeof(int));
  if (list == NULL) {
    return EXIT_FAILURE;
  }
  list[0] = 4;
  int *same_list = allocator_make_room(list, 1, &capacity, sizeof(int));
  int *longer_list = allocator_make_room(same_list, 16, &capacity, sizeof(int));
  if (longer_list == NULL) {
    allocator_free(same_list);
    return EXIT_FAILURE;
  }
  printf("%d %zu\n", longer_list[0], capacity);
  allocator_free(longer_list);
  return EXIT_SUCCESS;
}

/**
 * Give a block another size.
 *
 * @return int
 *   EXIT_SUCCESS when there is a block of each size; otherwise EXIT_FAILURE.
 */
static int test_resize(void) {
  int *numbers = allocator_allocate(2, sizeof(int));
  if (numbers == NULL) {
    return EXIT_FAILURE;
  }
  numbers[0] = 1;
  numbers[1] = 2;
  int *more_numbers = allocator_resize(numbers, 3, sizeof(int));
  if (more_numbers == NULL) {
    allocator_free(numbers);
    return EXIT_FAILURE;
  }
  more_numbers[2] = 3;
  printf("%d %d %d\n", more_numbers[0], more_numbers[1], more_numbers[2]);
  allocator_free(more_numbers);
  return EXIT_SUCCESS;
}

/**
 * Take a block with every byte 0.
 *
 * @return int
 *   EXIT_SUCCESS when there is one; otherwise EXIT_FAILURE.
 */
static int test_zeroed(void) {
  int *sums = allocator_allocate_zeroed(2, sizeof(int));
  if (sums == NULL) {
    return EXIT_FAILURE;
  }
  printf("%d %d\n", sums[0], sums[1]);
  allocator_free(sums);
  return EXIT_SUCCESS;
}

/**
 * Take an array of one type, and one with every value 0.
 *
 * @return int
 *   EXIT_SUCCESS when there are both; otherwise EXIT_FAILURE.
 */
static int test_types(void) {
  double *numbers = allocator_allocate_double(2);
  if (numbers == NULL) {
    return EXIT_FAILURE;
  }
  numbers[0] = 0.5;
  double *sums = allocator_allocate_zeroed_double(2);
  if (sums == NULL) {
    allocator_free(numbers);
    return EXIT_FAILURE;
  }
  printf("%.1f %.1f %.1f\n", numbers[0], sums[0], sums[1]);
  allocator_free(numbers);
  allocator_free(sums);
  return EXIT_SUCCESS;
}

/**
 * Run the functions that gcc's analyzer reads, once each: what they show it has
 * to be right too.
 *
 * @return int
 *   EXIT_SUCCESS when they gave their blocks; otherwise EXIT_FAILURE.
 */
int main(void) {
  int resize_status = test_resize();
  int zeroed_status = test_zeroed();
  int types_status = test_types();
  int list_status = test_list();
  int huge_status = test_huge_list();
  bool is_right = resize_status == EXIT_SUCCESS && zeroed_status == EXIT_SUCCESS && types_status == EXIT_SUCCESS;
  is_right = is_right && list_status == EXIT_SUCCESS && huge_status == EXIT_SUCCESS;
  return is_right ? EXIT_SUCCESS : EXIT_FAILURE;
}
