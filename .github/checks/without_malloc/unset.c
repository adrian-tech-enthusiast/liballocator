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
 * @file unset.c
 * @brief A program without an allocator, in a library without malloc().
 */

#include <stdio.h>
#include <stdlib.h>
#include <allocator.h>
#include <allocator_counter.h>

/**
 * Print what one check gave.
 *
 * @param int is_passed
 *   1 when it passed; otherwise 0.
 * @param const char *name
 *   What was checked.
 *
 * @return int
 *   0 when it passed; otherwise 1.
 */
static int report(int is_passed, const char *name) {
  const char *word = (is_passed == 1) ? "Passed" : "Failed";
  printf("[%s] %s.\n", word, name);
  return (is_passed == 1) ? 0 : 1;
}

/**
 * Ask for a block without an allocator, hand in an address that never was one, and start a
 * counter without a source, in a library that was built without malloc().
 *
 * @return int
 *   EXIT_SUCCESS when all of it is refused; otherwise EXIT_FAILURE.
 */
int main(void) {
  struct allocator_counter counter;
  void *block = allocator_allocate(1, 1);
  int number = 7;
  const void *resized = allocator_resize(&number, 2, sizeof(number));
  allocator_free(&number);
  int start_status = allocator_counter_start(&counter, NULL);
  int install_status = allocator_counter_install(&counter);
  int failure_count = report(block == NULL, "allocator_allocate(): no block without an allocator");
  failure_count += report(resized == NULL && number == 7, "allocator_resize() and allocator_free(): nothing happens to an address that never was a block");
  failure_count += report(start_status == 1, "allocator_counter_start(): no counter without a source");
  failure_count += report(install_status == 1, "allocator_counter_install(): no counter without a source");
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
