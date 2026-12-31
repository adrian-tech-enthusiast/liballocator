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
 * @file counter_text_unit_tests.c
 * @brief The tests of the words for the report of a counter.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <test.h>
#include "../include/allocator_counter_failures.h"
#include "../src/allocator_counter_text.h"
#include "counter_text_unit_tests.h"

/**
 * A report, and what comes out.
 */
struct text_case {

  /**
   * What is special about it.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The report: the requests that failed, the wrong rounds, and the first of them.
   *
   * @var struct allocator_counter_report report.
   */
  struct allocator_counter_report report;

  /**
   * How often the job has to ask.
   *
   * @var size_t request_count.
   */
  size_t request_count;

  /**
   * True when the report is right.
   *
   * @var bool is_right.
   */
  bool is_right;

  /**
   * The text.
   *
   * @var const char *text.
   */
  const char *text;
};

/**
 * The reports.
 */
static const struct text_case text_cases[] = {
  {"a right report", {3, 0, 0}, 3, true, "requests for memory that fail in turn: 3"},
  {"one request too few", {3, 0, 0}, 4, false, "requests for memory that fail in turn: 3 instead of 4"},
  {"one request too many", {5, 0, 0}, 4, false, "requests for memory that fail in turn: 5 instead of 4"},
  {"a wrong round", {3, 1, 2}, 3, false, "requests for memory that fail in turn: 3; wrong rounds: 1, the first is round 2"},
  {"another number, and wrong rounds", {4, 3, 1}, 3, false, "requests for memory that fail in turn: 4 instead of 3; wrong rounds: 3, the first is round 1"},
  {"a job that asks for nothing", {0, 1, 1}, 0, false, "requests for memory that fail in turn: 0; wrong rounds: 1, the first is round 1"},
};

/**
 * Put each report into words.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_texts(void) {
  int failure_count = 0;
  for (size_t i = 0; i < sizeof(text_cases) / sizeof(text_cases[0]); i++) {
    const struct text_case *test = &text_cases[i];
    struct allocator_counter_result result = allocator_counter_describe(test->request_count, &test->report);
    failure_count += unit_test_report("the answer of allocator_counter_describe()", result.is_right == test->is_right, test->name);
    failure_count += unit_test_text(test->name, result.text, test->text);
  }
  return failure_count;
}

/**
 * Put the largest numbers into words, which have to fit.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_longest_text(void) {
  size_t largest = SIZE_MAX;
  const struct allocator_counter_report report = {largest, largest, largest};
  char expected[2 * ALLOCATOR_COUNTER_TEXT_SIZE];
  (void)snprintf(expected, sizeof(expected), "requests for memory that fail in turn: %zu instead of %zu; wrong rounds: %zu, the first is round %zu", largest, largest - 1, largest, largest);
  struct allocator_counter_result result = allocator_counter_describe(largest - 1, &report);
  int failure_count = unit_test_report("the answer of allocator_counter_describe()", !result.is_right, "the largest numbers");
  failure_count += unit_test_text("the longest text isn't cut", result.text, expected);

  const struct counter_ways ways = {.alone = report, .with_all_after = report, .request_count = largest - 1};
  (void)snprintf(expected, sizeof(expected), "requests for memory that fail alone: %zu instead of %zu; wrong rounds: %zu, the first is round %zu. With all after them: %zu instead of %zu; wrong rounds: %zu, the first is round %zu", largest, largest - 1, largest, largest, largest, largest - 1, largest, largest);
  result = allocator_internal_counter_describe_ways(&ways);
  failure_count += unit_test_report("the answer of allocator_internal_counter_describe_ways()", !result.is_right, "the largest numbers in both ways");
  return failure_count + unit_test_text("the longest text of both ways isn't cut", result.text, expected);
}

/**
 * Leave the report out. The text says so, and the answer is no.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_missing_report(void) {
  struct allocator_counter_result result = allocator_counter_describe(3, NULL);
  int failure_count = unit_test_report("the answer of allocator_counter_describe()", !result.is_right, "no report");
  return failure_count + unit_test_text("the words without a report", result.text, "there is no report");
}

/** {@inheritdoc} */
int run_counter_text_unit_tests(void) {
  int failure_count = test_texts();
  failure_count += test_longest_text();
  failure_count += test_missing_report();
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
