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
 * @file install_main.c
 * @brief A program that starts with allocator_counter_install(), as a test program does.
 */

#include <stdio.h>
#include <stdlib.h>
#include "../include/allocator.h"
#include "../include/allocator_counter.h"

/**
 * Install a counter, and look at what it counts. It needs a program of its own: an
 * allocator is set once in each.
 *
 * @return int
 *   EXIT_SUCCESS when there is a block; otherwise EXIT_FAILURE.
 */
int main(void) {
  struct allocator_counter *counter = allocator_counter_of_program();
  int null_status = allocator_counter_install(NULL);
  int first_status = allocator_counter_install(counter);
  printf("allocator_counter_install() gives %d for NULL, and then %d.\n", null_status, first_status);
  if (first_status != 0) {
    return EXIT_FAILURE;
  }
  void *block = allocator_allocate(1, 1);
  if (block == NULL) {
    return EXIT_FAILURE;
  }

  // The choice is closed, and the counter goes on.
  struct allocator_counter late_counter;
  int late_status = allocator_counter_install(&late_counter);
  int second_status = allocator_counter_install(counter);
  size_t block_count = allocator_counter_blocks(counter);
  printf("Later it gives %d and %d, and the counter has %zu block.\n", late_status, second_status, block_count);

  // Another part of the program finds the same counter.
  const struct allocator_counter *found_counter = allocator_counter_of_program();
  size_t found_count = allocator_counter_blocks_of_context(found_counter);
  printf("The counter of the program is %s one, and has %zu block.\n", (found_counter == counter) ? "the same" : "another", found_count);
  allocator_free(block);
  block_count = allocator_counter_blocks(counter);
  printf("At the end it has %zu.\n", block_count);
  return EXIT_SUCCESS;
}
