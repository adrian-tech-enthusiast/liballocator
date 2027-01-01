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
 * @file allocator_counter_groups.h
 * @brief Run the groups of a test program, and find the one that leaves a block.
 *
 * It needs libtest 4 or later, which has the groups. The function stands here, so the library
 * itself doesn't need libtest.
 */

#ifndef ALLOCATOR_COUNTER_GROUPS_H
#define ALLOCATOR_COUNTER_GROUPS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <test.h>
#include "allocator_counter.h"
#include "allocator_status_codes.h"

/**
 * Give the number of blocks in use to unit_test_run_counted_groups(), which hands on what it got
 * for its last argument. A program calls allocator_counter_run_groups(), and not this.
 *
 * @param const void *context
 *   The counter.
 *
 * @return size_t
 *   The number of blocks; SIZE_MAX for NULL.
 */
static inline size_t allocator_counter_blocks_for_groups(const void *context) {
  const struct allocator_counter *counter = context;
  return allocator_counter_blocks(counter);
}

/**
 * Install the counter of the program, and run the groups of tests with
 * unit_test_run_counted_groups(), which also counts the blocks that each group leaves. It is all
 * that the main() of a test program does:
 *
 *   int main(void) {
 *     static const struct unit_test_group groups[] = {
 *       {"the reader", run_reader_unit_tests, "build"},
 *       {"missing memory", run_allocation_unit_tests, NULL},
 *     };
 *     return allocator_counter_run_groups(groups, sizeof(groups) / sizeof(groups[0]));
 *   }
 *
 * A test finds the counter with allocator_counter_of_program().
 *
 * @param const struct unit_test_group *groups
 *   The groups, in the order in which they run.
 * @param size_t count
 *   The number of groups.
 *
 * @return int
 *   The exit code for main(): EXIT_SUCCESS when every group passed. EXIT_FAILURE when one failed,
 *   when there is none, or when the counter can't be installed, which a line says then.
 */
static inline int allocator_counter_run_groups(const struct unit_test_group *groups, size_t count) {
  struct allocator_counter *counter = allocator_counter_of_program();
  enum allocator_status status = allocator_counter_install(counter);
  if (status != ALLOCATOR_OK) {
    // Its answer is the number of failures, which is 1 here.
    (void)unit_test_report("allocator_counter_run_groups()", "the counter is set before any other allocator, and before the first block", false);
    return EXIT_FAILURE;
  }
  return unit_test_run_counted_groups(groups, count, allocator_counter_blocks_for_groups, counter);
}

#endif // ALLOCATOR_COUNTER_GROUPS_H
