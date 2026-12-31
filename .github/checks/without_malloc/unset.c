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

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <allocator.h>
#include <allocator_counter.h>
#include <allocator_counter_limits.h>
#include <allocator_stress.h>
#include <allocator_strict.h>

/**
 * Print what one check gave.
 *
 * @param bool is_passed
 *   True when it passed.
 * @param const char *name
 *   What was checked.
 *
 * @return int
 *   0 when it passed; otherwise 1.
 */
static int report(bool is_passed, const char *name) {
  const char *word = is_passed ? "Passed" : "Failed";
  printf("[%s] %s.\n", word, name);
  return is_passed ? 0 : 1;
}

/**
 * Install each allocator that needs a source, in a library that was built without malloc().
 *
 * @return int
 *   The number of those that weren't refused.
 */
static int install_without_source(void) {
  static struct allocator_counter counter;
  static struct allocator_strict strict;
  static struct allocator_stress stress;
  enum allocator_status counter_status = allocator_counter_install(&counter);
  enum allocator_status measuring_status = allocator_counter_install_measuring(&counter);
  enum allocator_status strict_status = allocator_strict_install(&strict, 1000);
  enum allocator_status stress_status = allocator_stress_install(&stress);
  int failure_count = report(counter_status == ALLOCATOR_BAD_ARGUMENT, "allocator_counter_install(): no counter without a source");
  failure_count += report(measuring_status == ALLOCATOR_BAD_ARGUMENT, "allocator_counter_install_measuring(): none that measures either");
  failure_count += report(strict_status == ALLOCATOR_BAD_ARGUMENT, "allocator_strict_install(): no strict allocator without a source");
  failure_count += report(stress_status == ALLOCATOR_BAD_ARGUMENT, "allocator_stress_install(): no stress allocator without a source");
  return failure_count;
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
  enum allocator_status start_status = allocator_counter_start(&counter, NULL);
  int failure_count = report(block == NULL, "allocator_allocate(): no block without an allocator");
  failure_count += report(resized == NULL && number == 7, "allocator_resize() and allocator_free(): nothing happens to an address that never was a block");
  failure_count += report(start_status == ALLOCATOR_BAD_ARGUMENT, "allocator_counter_start(): no counter without a source");
  failure_count += install_without_source();
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
