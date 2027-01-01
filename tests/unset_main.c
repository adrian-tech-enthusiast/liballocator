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
 * @file unset_main.c
 * @brief A program that sets no allocator, and tries to set one too late.
 */

#include <stdio.h>
#include <stdlib.h>
#include "../include/allocator.h"
#include "../include/allocator_counter.h"

/**
 * Give no block. Nobody may ask for one here: the allocator comes too late.
 *
 * @param size_t size
 *   Not used.
 * @param void *context
 *   Not used.
 *
 * @return void*
 *   NULL.
 */
static void* allocate_nothing(size_t size, void *context) {
  (void)size;
  (void)context;
  return NULL;
}

/**
 * Give no block of another size, for the same allocator.
 *
 * @param void *block
 *   Not used.
 * @param size_t size
 *   Not used.
 * @param void *context
 *   Not used.
 *
 * @return void*
 *   NULL.
 */
static void* resize_nothing(void *block, size_t size, void *context) {
  (void)block;
  (void)size;
  (void)context;
  return NULL;
}

/**
 * Free nothing, for the same allocator.
 *
 * @param void *block
 *   Not used.
 * @param void *context
 *   Not used.
 */
static void free_nothing(void *block, void *context) {
  (void)block;
  (void)context;
}

/**
 * Set an allocator after the first block, which would go back to the wrong one.
 */
static void set_allocator_too_late(void) {
  const struct allocator late_allocator = {allocate_nothing, resize_nothing, free_nothing, NULL};
  enum allocator_status late_status = allocator_set(&late_allocator);
  const char *late_text = allocator_status_text(late_status);
  printf("allocator_set() after the first block: %s\n", late_text);
}

/**
 * Use C's own functions, with an attempt to set others between two sizes of a block.
 *
 * @return int
 *   EXIT_SUCCESS when there is a block of each size; otherwise EXIT_FAILURE.
 */
static int use_default_allocator(void) {
  int *numbers = allocator_allocate(2, sizeof(*numbers));
  if (numbers == NULL) {
    return EXIT_FAILURE;
  }
  numbers[0] = 1;
  numbers[1] = 2;
  set_allocator_too_late();
  int *more_numbers = allocator_resize(numbers, 3, sizeof(*numbers));
  if (more_numbers == NULL) {
    allocator_free(numbers);
    return EXIT_FAILURE;
  }
  more_numbers[2] = 3;
  printf("The numbers are %d, %d and %d.\n", more_numbers[0], more_numbers[1], more_numbers[2]);
  allocator_free(more_numbers);
  return EXIT_SUCCESS;
}

/**
 * Start a counter without a source: it takes C's own functions too.
 *
 * @return int
 *   EXIT_SUCCESS when it starts; otherwise EXIT_FAILURE.
 */
static int use_counter_without_source(void) {
  struct allocator_counter counter;
  enum allocator_status start_status = allocator_counter_start(&counter, NULL);
  if (start_status != ALLOCATOR_OK) {
    return EXIT_FAILURE;
  }
  struct allocator functions = allocator_counter_functions(&counter);
  void *block = functions.allocate(1, functions.context);
  size_t block_count = allocator_counter_blocks(&counter);
  printf("The counter has %zu block.\n", block_count);
  if (block != NULL) {
    functions.release(block, functions.context);
  }
  return EXIT_SUCCESS;
}

/**
 * Use the library as a program does that sets no allocator. It needs a program of its
 * own: an allocator is set once in each.
 *
 * @return int
 *   EXIT_SUCCESS when each step works; otherwise EXIT_FAILURE.
 */
int main(void) {
  int default_status = use_default_allocator();
  if (default_status != EXIT_SUCCESS) {
    return default_status;
  }
  return use_counter_without_source();
}
