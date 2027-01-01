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
 * @file main.c
 * @brief The test program: every group of unit tests.
 */

#include <test.h>
#include "apart_unit_tests.h"
#include "arena_unit_tests.h"
#include "arrays_unit_tests.h"
#include "block_table_unit_tests.h"
#include "counter_text_unit_tests.h"
#include "counter_unit_tests.h"
#include "every_allocator_unit_tests.h"
#include "list_unit_tests.h"
#include "measure_unit_tests.h"
#include "null_unit_tests.h"
#include "number_list_unit_tests.h"
#include "overlap_unit_tests.h"
#include "pool_unit_tests.h"
#include "set_unit_tests.h"
#include "size_unit_tests.h"
#include "status_unit_tests.h"
#include "strict_mistakes_unit_tests.h"
#include "strict_unit_tests.h"
#include "stress_unit_tests.h"
#include "thread_unit_tests.h"
#include "typed_unit_tests.h"

/**
 * The groups of tests, in the order in which they run.
 */
static const struct unit_test_group groups[] = {
  {"allocator_set(), first of all: it sets the allocator that the others use", run_set_unit_tests, NULL},
  {"the three functions on every allocator", run_every_allocator_unit_tests, NULL},
  {"the counter", run_counter_unit_tests, NULL},
  {"the words for the report of a counter", run_counter_text_unit_tests, NULL},
  {"the arena", run_arena_unit_tests, NULL},
  {"several threads", run_thread_unit_tests, NULL},
  {"the sizes", run_size_unit_tests, NULL},
  {"the sentences for the answers", run_status_unit_tests, NULL},
  {"the table of blocks", run_block_table_unit_tests, NULL},
  {"the mistakes that the strict allocator finds", run_strict_mistakes_unit_tests, NULL},
  {"the strict allocator", run_strict_unit_tests, NULL},
  {"a counter that measures", run_measure_unit_tests, NULL},
  {"the stress allocator", run_stress_unit_tests, NULL},
  {"the lists of numbers", run_number_list_unit_tests, NULL},
  {"the pool", run_pool_unit_tests, NULL},
  {"the list that grows", run_list_unit_tests, NULL},
  {"the arrays of an object", run_arrays_unit_tests, NULL},
  {"two blocks that overlap", run_overlap_unit_tests, NULL},
  {"lists of blocks that overlap", run_apart_unit_tests, NULL},
  {"arrays of one type, tables and texts", run_typed_unit_tests, NULL},
  {"calls with NULL", run_null_unit_tests, NULL},
};

/**
 * Run every unit test. Each group counts its own blocks.
 *
 * @return int
 *   EXIT_SUCCESS when all of them pass; otherwise EXIT_FAILURE.
 */
int main(void) {
  return unit_test_run_groups(groups, sizeof(groups) / sizeof(groups[0]));
}
