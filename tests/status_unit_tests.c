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
 * @file status_unit_tests.c
 * @brief The tests of the sentences for the answers of the library.
 */

#include <stddef.h>
#include <test.h>
#include "../include/allocator_status_codes.h"
#include "status_unit_tests.h"

/**
 * A status, and what a program can tell its user.
 */
struct status_case {

  /**
   * What is checked.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The status.
   *
   * @var enum allocator_status status.
   */
  enum allocator_status status;

  /**
   * Its sentence.
   *
   * @var const char *text.
   */
  const char *text;
};

/**
 * Every status, and the first number that is none.
 */
static const struct status_case status_cases[] = {
  {"the sentence of ALLOCATOR_OK", ALLOCATOR_OK, "It worked."},
  {"the sentence of ALLOCATOR_BAD_ARGUMENT", ALLOCATOR_BAD_ARGUMENT, "The call is wrong: a pointer is NULL, a number is out of its range, or an allocator lacks a function."},
  {"the sentence of ALLOCATOR_NO_MEMORY", ALLOCATOR_NO_MEMORY, "There is not enough memory."},
  {"the sentence of ALLOCATOR_TOO_LARGE", ALLOCATOR_TOO_LARGE, "An array is larger than any memory: its count is too large, or its size doesn't fit into a size_t."},
  {"the sentence of ALLOCATOR_TOO_LATE", ALLOCATOR_TOO_LATE, "The allocator was chosen before, or has given a block already."},
  {"the sentence of the number behind the last status", (enum allocator_status)5, "This number is no status of liballocator."},
};

/** {@inheritdoc} */
size_t run_status_unit_tests(void) {
  size_t failure_count = 0;
  for (size_t i = 0; i < sizeof(status_cases) / sizeof(status_cases[0]); i++) {
    const char *text = allocator_status_text(status_cases[i].status);
    failure_count += unit_test_text(status_cases[i].name, text, status_cases[i].text);
  }
  return failure_count;
}
