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
 * @file sizes.c
 * @brief A program that includes the headers for sizes and overlaps, and links no library.
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <allocator_overlap.h>
#include <allocator_size.h>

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
 * Call each function of the two headers once with a good answer and once with the other one.
 *
 * @return int
 *   EXIT_SUCCESS when each answer is right; otherwise EXIT_FAILURE.
 */
int main(void) {
  static const char room[10];
  const struct allocator_block apart[] = {
    {.start = room, .size = 5, .is_written = false},
    {.start = room + 5, .size = 5, .is_written = true},
  };
  const struct allocator_block shared[] = {
    {.start = room, .size = 6, .is_written = false},
    {.start = room + 5, .size = 5, .is_written = true},
  };
  size_t product = allocator_size_multiply(6, 7);
  size_t large_product = allocator_size_multiply(SIZE_MAX, 2);
  size_t sum = allocator_size_add(6, 7);
  size_t large_sum = allocator_size_add(SIZE_MAX, 2);
  bool is_shared = allocator_are_overlapping(room, 6, room + 5, 5);
  bool is_beside = !allocator_are_overlapping(room, 5, room + 5, 5);
  bool is_apart = allocator_are_apart(apart, 2);
  bool is_refused = !allocator_are_apart(shared, 2);
  struct allocator_block read = allocator_read_doubles(NULL, 2);
  struct allocator_block written = allocator_written_doubles(NULL, 2);
  int failure_count = report(product == 42 && large_product == SIZE_MAX, "allocator_size_multiply() without the library");
  failure_count += report(sum == 13 && large_sum == SIZE_MAX, "allocator_size_add() without the library");
  failure_count += report(is_shared && is_beside, "allocator_are_overlapping() without the library");
  failure_count += report(is_apart && is_refused, "allocator_are_apart() without the library");
  failure_count += report(read.size == 2 * sizeof(double) && !read.is_written, "allocator_read_doubles() without the library");
  failure_count += report(written.size == 2 * sizeof(double) && written.is_written, "allocator_written_doubles() without the library");
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
