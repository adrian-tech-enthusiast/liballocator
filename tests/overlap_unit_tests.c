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
 * @file overlap_unit_tests.c
 * @brief The tests of two blocks that share memory.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <test.h>
#include "../include/allocator.h"
#include "overlap_unit_tests.h"

/**
 * The function that these tests check.
 */
#define SUBJECT "allocator_are_overlapping()"

/**
 * The bytes in which the blocks lie.
 */
#define ROOM_SIZE 24

/**
 * The most bytes that a block has when all pairs are compared.
 */
#define MOST_BYTES 7

/**
 * The bytes in which the blocks lie. Nobody reads or writes them: only their
 * addresses matter.
 */
static const unsigned char room[ROOM_SIZE];

/**
 * Two blocks in the room.
 */
struct block_pair {

  /**
   * How they lie.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * Where the first one starts.
   *
   * @var size_t first_start.
   */
  size_t first_start;

  /**
   * The bytes of the first one.
   *
   * @var size_t first_size.
   */
  size_t first_size;

  /**
   * Where the second one starts.
   *
   * @var size_t second_start.
   */
  size_t second_start;

  /**
   * The bytes of the second one.
   *
   * @var size_t second_size.
   */
  size_t second_size;

  /**
   * True when they share a byte.
   *
   * @var bool expected.
   */
  bool expected;
};

/**
 * The pairs. Most of them have two sizes that differ, so that mixing them up shows.
 */
static const struct block_pair pairs[] = {
  {"one block twice", 8, 5, 8, 5, true},
  {"one byte twice", 8, 1, 8, 1, true},
  {"two blocks with the same start", 8, 5, 8, 3, true},
  {"two blocks with the same end", 8, 5, 10, 3, true},
  {"the last byte of the first one", 8, 5, 12, 3, true},
  {"a block inside the other one", 8, 7, 10, 2, true},
  {"a block right behind the other one", 8, 5, 13, 3, false},
  {"a block far behind the other one", 0, 5, 20, 3, false},
  {"an empty block at the start of the other one", 8, 5, 8, 0, false},
  {"an empty block in the middle of the other one", 8, 5, 10, 0, false},
  {"an empty block at the end of the other one", 8, 5, 13, 0, false},
  {"two empty blocks in one place", 8, 0, 8, 0, false},
  {"a size that didn't fit, and a block behind the start", 8, SIZE_MAX, 10, 3, true},
  {"a size that didn't fit, and the byte before the start", 8, SIZE_MAX, 7, 1, true},
  {"a size that didn't fit, and an empty block", 8, SIZE_MAX, 10, 0, false},
};

/**
 * Check each pair in both orders.
 *
 * @return int
 *   The number of tests that failed.
 */
static int check_pairs(void) {
  int failure_count = 0;
  for (size_t i = 0; i < sizeof(pairs) / sizeof(pairs[0]); i++) {
    const struct block_pair *pair = &pairs[i];
    const unsigned char *first = &room[pair->first_start];
    const unsigned char *second = &room[pair->second_start];
    bool answer = allocator_are_overlapping(first, pair->first_size, second, pair->second_size);
    bool other_answer = allocator_are_overlapping(second, pair->second_size, first, pair->first_size);
    failure_count += unit_test_report(SUBJECT, answer == pair->expected && other_answer == pair->expected, pair->name);
  }
  return failure_count;
}

/**
 * Check that NULL shares nothing, whatever its size is.
 *
 * @return int
 *   The number of tests that failed.
 */
static int check_null(void) {
  bool empty_answer = allocator_are_overlapping(NULL, 0, room, ROOM_SIZE);
  bool first_answer = allocator_are_overlapping(NULL, SIZE_MAX, room, ROOM_SIZE);
  bool second_answer = allocator_are_overlapping(room, ROOM_SIZE, NULL, SIZE_MAX);
  bool both_answer = allocator_are_overlapping(NULL, 5, NULL, 5);
  int failure_count = unit_test_report(SUBJECT, !empty_answer, "NULL with a size of 0");
  failure_count += unit_test_report(SUBJECT, !first_answer, "NULL as the first block");
  failure_count += unit_test_report(SUBJECT, !second_answer, "NULL as the second block");
  failure_count += unit_test_report(SUBJECT, !both_answer, "NULL twice");
  return failure_count;
}

/**
 * Search for a byte that two blocks in the room share, one byte after the other.
 *
 * @param const struct block_pair *pair
 *   The two blocks.
 *
 * @return bool
 *   True when there is one.
 */
static bool search_shared_byte(const struct block_pair *pair) {
  for (size_t i = 0; i < pair->first_size; i++) {
    for (size_t k = 0; k < pair->second_size; k++) {
      if (pair->first_start + i == pair->second_start + k) {
        return true;
      }
    }
  }
  return false;
}

/**
 * Compare one block with all the blocks of the room, and count the wrong answers.
 *
 * @param struct block_pair *pair
 *   The first block. The second one changes.
 *
 * @return size_t
 *   How many answers differ from the search.
 */
static size_t count_wrong_answers(struct block_pair *pair) {
  const unsigned char *first = &room[pair->first_start];
  size_t wrong_count = 0;
  for (pair->second_start = 0; pair->second_start < ROOM_SIZE - MOST_BYTES; pair->second_start++) {
    const unsigned char *second = &room[pair->second_start];
    for (pair->second_size = 0; pair->second_size <= MOST_BYTES; pair->second_size++) {
      bool answer = allocator_are_overlapping(first, pair->first_size, second, pair->second_size);
      bool expected = search_shared_byte(pair);
      wrong_count += (answer == expected) ? 0 : 1;
    }
  }
  return wrong_count;
}

/**
 * Compare all pairs of blocks of at most MOST_BYTES bytes with the search.
 *
 * @return int
 *   The number of tests that failed.
 */
static int check_all_pairs(void) {
  size_t wrong_count = 0;
  for (size_t start = 0; start < ROOM_SIZE - MOST_BYTES; start++) {
    for (size_t size = 0; size <= MOST_BYTES; size++) {
      struct block_pair pair = {.name = "", .first_start = start, .first_size = size};
      wrong_count += count_wrong_answers(&pair);
    }
  }
  return unit_test_report(SUBJECT, wrong_count == 0, "all pairs of small blocks, compared byte by byte");
}

/** {@inheritdoc} */
int run_overlap_unit_tests(void) {
  int failure_count = check_pairs();
  failure_count += check_null();
  failure_count += check_all_pairs();
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
