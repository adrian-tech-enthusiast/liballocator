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
 * @file allocator_counter_text.c
 * @brief Put the report of a run into words. It has a file of its own, because only this one needs
 *   snprintf(): a program without the function doesn't link it from the static library.
 */

#include <stdio.h>
#include <string.h>
#include <num.h>
#include "../include/allocator_counter.h"
#include "allocator_counter_text.h"

/**
 * Room for the words about another number: 12 letters, a number of up to 20 digits, and the
 * closing zero byte.
 */
#define WANTED_SIZE 33

/**
 * Room for the words about wrong rounds: 37 letters, two such numbers, and the closing zero
 * byte.
 */
#define ROUNDS_SIZE 78

/**
 * Room for what one way has shown: a number of up to 20 digits, both words above, and the
 * closing zero byte.
 */
#define FINDINGS_SIZE (20 + WANTED_SIZE + ROUNDS_SIZE - 1)

/** {@inheritdoc} */
void allocator_internal_counter_copy_text(const char *source, char *text, size_t size) {
  size_t length = strlen(source);
  size_t kept_length = num_smaller_size(length, size - 1);
  memcpy(text, source, kept_length);
  text[kept_length] = '\0';
}

/**
 * Write what one way has shown: "3", and when something is wrong, more behind it:
 * "3 instead of 4; wrong rounds: 1, the first is round 2".
 *
 * @param const struct allocator_counter_report *report
 *   The report of the way.
 * @param size_t request_count
 *   How often the job has to ask for memory.
 * @param char findings[FINDINGS_SIZE]
 *   Receives the words.
 *
 * @return int
 *   1 when the job asked so often, and no round was wrong; otherwise 0.
 */
static int write_findings(const struct allocator_counter_report *report, size_t request_count, char findings[FINDINGS_SIZE]) {
  // Each array has room for the largest numbers, so none of these texts is cut.
  char wanted[WANTED_SIZE] = "";
  if (report->failed_count != request_count) {
    (void)snprintf(wanted, sizeof(wanted), " instead of %zu", request_count); // It fits.
  }
  char rounds[ROUNDS_SIZE] = "";
  if (report->wrong_count > 0) {
    (void)snprintf(rounds, sizeof(rounds), "; wrong rounds: %zu, the first is round %zu", report->wrong_count, report->first_wrong); // It fits.
  }
  (void)snprintf(findings, FINDINGS_SIZE, "%zu%s%s", report->failed_count, wanted, rounds); // It fits.
  return report->failed_count == request_count && report->wrong_count == 0;
}

/** {@inheritdoc} */
int allocator_counter_describe(const struct allocator_counter_report *report, size_t request_count, char *text, size_t size) {
  if (report == NULL || text == NULL || size == 0) {
    return 0;
  }
  char findings[FINDINGS_SIZE];
  int is_right = write_findings(report, request_count, findings);
  char words[ALLOCATOR_COUNTER_TEXT_SIZE];
  (void)snprintf(words, sizeof(words), "requests for memory that fail in turn: %s", findings); // It fits.
  allocator_internal_counter_copy_text(words, text, size);
  return is_right;
}

/** {@inheritdoc} */
int allocator_internal_counter_describe_ways(const struct counter_ways *ways, char *text, size_t size) {
  char alone[FINDINGS_SIZE];
  char with_all_after[FINDINGS_SIZE];
  int is_alone_right = write_findings(&ways->alone, ways->request_count, alone);
  int is_with_all_right = write_findings(&ways->with_all_after, ways->request_count, with_all_after);
  int is_right = is_alone_right != 0 && is_with_all_right != 0;

  // Two right ways have the same findings. A mistake in one of them says more beside the other.
  char words[ALLOCATOR_COUNTER_TEXT_SIZE];
  if (is_right != 0) {
    (void)snprintf(words, sizeof(words), "requests for memory that fail, alone and with all after them: %s", alone); // It fits.
  } else {
    (void)snprintf(words, sizeof(words), "requests for memory that fail alone: %s. With all after them: %s", alone, with_all_after); // It fits.
  }
  allocator_internal_counter_copy_text(words, text, size);
  return is_right;
}
