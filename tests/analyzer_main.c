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
 * Add an item that is larger than any memory to a list, with both calls.
 *
 * @return int
 *   EXIT_SUCCESS when it is refused; otherwise EXIT_FAILURE.
 */
static int test_huge_list(void) {
  struct allocator_list list;
  allocator_list_start(&list, SIZE_MAX / 32);
#ifndef __SANITIZE_ADDRESS__ // It ends a program that asks for so much.
  const void *place = allocator_list_add(&list);
  if (place != NULL) {
    printf("There is an item at %p.\n", place); // Without a use, gcc leaves the request out.
    allocator_list_free(&list);
    return EXIT_FAILURE;
  }
  const void *first_place = allocator_list_add_many(&list, 2);
  if (first_place != NULL) {
    printf("There are two items at %p.\n", first_place);
    allocator_list_free(&list);
    return EXIT_FAILURE;
  }
#endif
  printf("%zu %zu\n", list.count, list.capacity);
  return EXIT_SUCCESS;
}

/**
 * Let a list grow, take one item out, and use the list again after both ways to empty it.
 *
 * @return int
 *   EXIT_SUCCESS when it had room for its items; otherwise EXIT_FAILURE.
 */
static int test_list(void) {
  struct allocator_list list;
  allocator_list_start(&list, sizeof(int));
  for (int i = 0; i < 17; i++) {
    int *place = allocator_list_add(&list);
    if (place == NULL) {
      allocator_list_free(&list);
      return EXIT_FAILURE;
    }
    *place = 4 + i;
  }
  const int *numbers = list.items;
  printf("%d %zu %zu\n", numbers[0], list.count, list.capacity);
  allocator_list_remove(&list, 17);
  allocator_list_remove(&list, 0);
  printf("%d %zu %zu\n", numbers[0], list.count, list.capacity);
  allocator_list_clear(&list);
  printf("%zu %zu\n", list.count, list.capacity);

  // The list grows for the first 33 items, and has room for the next ones.
  for (int round = 0; round < 2; round++) {
    allocator_list_clear(&list);
    int *places = allocator_list_add_many(&list, 33);
    if (places == NULL) {
      allocator_list_free(&list);
      return EXIT_FAILURE;
    }
    places[32] = 6 + round;
    printf("%d %zu %zu\n", places[32], list.count, list.capacity);
  }
  allocator_list_free(&list);
  printf("%zu %zu\n", list.count, list.capacity);
  return EXIT_SUCCESS;
}

/**
 * Give a block another size.
 *
 * @return int
 *   EXIT_SUCCESS when there is a block of each size; otherwise EXIT_FAILURE.
 */
static int test_resize(void) {
  int *numbers = allocator_allocate(2, sizeof(*numbers));
  if (numbers == NULL) {
    return EXIT_FAILURE;
  }
  numbers[0] = 1;
  numbers[1] = 2;
  int *more_numbers = allocator_resize(numbers, 3, sizeof(*numbers));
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
  int *sums = allocator_allocate_zeroed(2, sizeof(*sums));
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
