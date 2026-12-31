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
  enum allocator_status null_status = allocator_counter_install(NULL);
  enum allocator_status first_status = allocator_counter_install(counter);
  const char *null_text = allocator_status_text(null_status);
  const char *first_text = allocator_status_text(first_status);
  printf("allocator_counter_install() for NULL: %s\nallocator_counter_install() for a counter: %s\n", null_text, first_text);
  if (first_status != ALLOCATOR_OK) {
    return EXIT_FAILURE;
  }
  void *block = allocator_allocate(1, 1);
  if (block == NULL) {
    return EXIT_FAILURE;
  }

  // The choice is closed, and the counter goes on.
  struct allocator_counter late_counter;
  enum allocator_status late_status = allocator_counter_install(&late_counter);
  enum allocator_status second_status = allocator_counter_install(counter);
  size_t block_count = allocator_counter_blocks(counter);
  const char *late_text = allocator_status_text(late_status);
  const char *second_text = allocator_status_text(second_status);
  printf("Later, for another counter: %s\nLater, for the same counter: %s\nThe counter has %zu block.\n", late_text, second_text, block_count);

  // Another part of the program finds the same counter.
  const struct allocator_counter *found_counter = allocator_counter_of_program();
  size_t found_count = allocator_counter_blocks_of_context(found_counter);
  printf("The counter of the program is %s one, and has %zu block.\n", (found_counter == counter) ? "the same" : "another", found_count);
  allocator_free(block);
  block_count = allocator_counter_blocks(counter);
  printf("At the end it has %zu.\n", block_count);
  return EXIT_SUCCESS;
}
