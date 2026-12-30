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

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <test.h>
#include "../src/allocator_counter_text.h"
#include "counter_text_unit_tests.h"

/**
 * A report, the room for its words, and what comes out.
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
   * The room for the text.
   *
   * @var size_t size.
   */
  size_t size;

  /**
   * Whether the report is right.
   *
   * @var int is_right.
   */
  int is_right;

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
  {"a right report", {3, 0, 0}, 3, ALLOCATOR_COUNTER_TEXT_SIZE, 1, "requests for memory that fail in turn: 3"},
  {"one request too few", {3, 0, 0}, 4, ALLOCATOR_COUNTER_TEXT_SIZE, 0, "requests for memory that fail in turn: 3 instead of 4"},
  {"one request too many", {5, 0, 0}, 4, ALLOCATOR_COUNTER_TEXT_SIZE, 0, "requests for memory that fail in turn: 5 instead of 4"},
  {"a wrong round", {3, 1, 2}, 3, ALLOCATOR_COUNTER_TEXT_SIZE, 0, "requests for memory that fail in turn: 3; wrong rounds: 1, the first is round 2"},
  {"another number, and wrong rounds", {4, 3, 1}, 3, ALLOCATOR_COUNTER_TEXT_SIZE, 0, "requests for memory that fail in turn: 4 instead of 3; wrong rounds: 3, the first is round 1"},
  {"a job that asks for nothing", {0, 1, 1}, 0, ALLOCATOR_COUNTER_TEXT_SIZE, 0, "requests for memory that fail in turn: 0; wrong rounds: 1, the first is round 1"},
  {"just enough room", {3, 0, 0}, 3, 41, 1, "requests for memory that fail in turn: 3"},
  {"one byte too little", {3, 0, 0}, 3, 40, 1, "requests for memory that fail in turn: "},
  {"wrong rounds that are cut off", {3, 1, 2}, 3, 41, 0, "requests for memory that fail in turn: 3"},
  {"room for the end alone", {3, 0, 0}, 3, 1, 1, ""},
};

/**
 * Put each report into words. The byte behind the room has to stay.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_texts(void) {
  int failure_count = 0;
  for (size_t i = 0; i < sizeof(text_cases) / sizeof(text_cases[0]); i++) {
    const struct text_case *test = &text_cases[i];
    char text[ALLOCATOR_COUNTER_TEXT_SIZE + 1];
    unit_test_mark_values(text, sizeof(text), 1);
    int is_right = allocator_counter_describe(&test->report, test->request_count, text, test->size);
    size_t change_count = unit_test_count_changes(&text[test->size], 1, 1);
    failure_count += unit_test_report("the answer of allocator_counter_describe()", is_right == test->is_right, test->name);
    failure_count += unit_test_text(test->name, text, test->text);
    failure_count += unit_test_report("the byte behind the text", change_count == 0, test->name);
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
  char text[ALLOCATOR_COUNTER_TEXT_SIZE];
  int is_right = allocator_counter_describe(&report, largest - 1, text, sizeof(text));
  int failure_count = unit_test_report("the answer of allocator_counter_describe()", is_right == 0, "the largest numbers");
  failure_count += unit_test_text("the longest text isn't cut", text, expected);

  const struct counter_ways ways = {.alone = report, .with_all_after = report, .request_count = largest - 1};
  (void)snprintf(expected, sizeof(expected), "requests for memory that fail alone: %zu instead of %zu; wrong rounds: %zu, the first is round %zu. With all after them: %zu instead of %zu; wrong rounds: %zu, the first is round %zu", largest, largest - 1, largest, largest, largest, largest - 1, largest, largest);
  is_right = allocator_internal_counter_describe_ways(&ways, text, sizeof(text));
  failure_count += unit_test_report("the answer of allocator_internal_counter_describe_ways()", is_right == 0, "the largest numbers in both ways");
  return failure_count + unit_test_text("the longest text of both ways isn't cut", text, expected);
}

/**
 * Leave out one thing after the other. Nothing may be written then.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_missing_arguments(void) {
  const struct allocator_counter_report report = {3, 0, 0};
  char text[ALLOCATOR_COUNTER_TEXT_SIZE];
  unit_test_mark_values(text, sizeof(text), 1);
  int without_report = allocator_counter_describe(NULL, 3, text, sizeof(text));
  int without_text = allocator_counter_describe(&report, 3, NULL, sizeof(text));
  int without_room = allocator_counter_describe(&report, 3, text, 0);
  size_t change_count = unit_test_count_changes(text, sizeof(text), 1);
  int failure_count = unit_test_report("the answer of allocator_counter_describe()", without_report == 0, "no report");
  failure_count += unit_test_report("the answer of allocator_counter_describe()", without_text == 0, "no text");
  failure_count += unit_test_report("the answer of allocator_counter_describe()", without_room == 0, "no room");
  return failure_count + unit_test_report("allocator_counter_describe()", change_count == 0, "without one of them, nothing is written");
}

/** {@inheritdoc} */
int run_counter_text_unit_tests(void) {
  int failure_count = test_texts();
  failure_count += test_longest_text();
  failure_count += test_missing_arguments();
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
