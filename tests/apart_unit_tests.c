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
 * @file apart_unit_tests.c
 * @brief The tests of lists of blocks, of which a function writes some.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <test.h>
#include "../include/allocator.h"
#include "apart_unit_tests.h"

/**
 * The function that these tests check.
 */
#define SUBJECT "allocator_are_apart()"

/**
 * The bytes in which the blocks of a list with a name lie.
 */
#define ROOM_SIZE 24

/**
 * The number of blocks in each list with a name.
 */
#define LIST_SIZE 3

/**
 * When all lists of small blocks are compared: the starts of a block, its largest size, the
 * bytes in which the blocks lie then, and the number of different blocks. Each one has a
 * start, a size from 0 on, and is written or not.
 */
#define SMALL_STARTS 4
#define SMALL_SIZE 2
#define SMALL_ROOM (SMALL_STARTS + SMALL_SIZE)
#define SMALL_BLOCKS (SMALL_STARTS * (SMALL_SIZE + 1) * 2)

/**
 * The bytes in which the blocks lie. Nobody reads or writes them: only their addresses
 * matter.
 */
static const unsigned char room[ROOM_SIZE];

/**
 * A list of three blocks.
 */
struct block_list {

  /**
   * What the list has.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The blocks.
   *
   * @var struct allocator_block blocks[LIST_SIZE].
   */
  struct allocator_block blocks[LIST_SIZE];

  /**
   * True when no written block shares a byte.
   *
   * @var bool expected.
   */
  bool expected;
};

/**
 * The lists. The blocks of the first one touch each other. The sizes differ, so that mixing
 * them up shows.
 */
static const struct block_list lists[] = {
  {"three written blocks side by side", {{&room[0], 5, true}, {&room[5], 7, true}, {&room[12], 3, true}}, true},
  {"three blocks in one place that are only read", {{&room[4], 5, false}, {&room[4], 5, false}, {&room[4], 5, false}}, true},
  {"the first block written, and the second one read there", {{&room[0], 5, true}, {&room[4], 7, false}, {&room[12], 3, false}}, false},
  {"the first block read, and the second one written there", {{&room[0], 5, false}, {&room[4], 7, true}, {&room[12], 3, false}}, false},
  {"the first block written, and the third one read there", {{&room[0], 5, true}, {&room[12], 7, false}, {&room[4], 3, false}}, false},
  {"the first block read, and the third one written there", {{&room[0], 5, false}, {&room[12], 7, false}, {&room[4], 3, true}}, false},
  {"the second block written, and the third one read there", {{&room[0], 3, false}, {&room[12], 5, true}, {&room[16], 7, false}}, false},
  {"the second block read, and the third one written there", {{&room[0], 3, false}, {&room[12], 5, false}, {&room[16], 7, true}}, false},
  {"two written blocks with a byte in common", {{&room[0], 3, false}, {&room[12], 5, true}, {&room[16], 7, true}}, false},
  {"two read blocks with a byte in common, and a written one far away", {{&room[0], 5, false}, {&room[4], 7, false}, {&room[16], 3, true}}, true},
  {"a written block that was left out, whatever its size is", {{&room[0], 5, true}, {NULL, SIZE_MAX, true}, {&room[12], 3, true}}, true},
  {"two written blocks that were left out", {{NULL, 5, true}, {&room[0], 5, true}, {NULL, 5, true}}, true},
  {"an empty written block inside another one", {{&room[0], 5, true}, {&room[2], 0, true}, {&room[12], 3, true}}, true},
  {"a size that didn't fit, and a written block behind the start", {{&room[4], SIZE_MAX, false}, {&room[12], 5, true}, {NULL, 0, false}}, false},
};

/**
 * Check each list with a name.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t check_lists(void) {
  size_t failure_count = 0;
  for (size_t i = 0; i < sizeof(lists) / sizeof(lists[0]); i++) {
    bool answer = allocator_are_apart(lists[i].blocks, LIST_SIZE);
    failure_count += unit_test_report(SUBJECT, lists[i].name, answer == lists[i].expected);
  }
  return failure_count;
}

/**
 * Check shorter lists, and no list. The two blocks here are written in one place, so a number
 * below 2 has to end the list before it.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t check_counts(void) {
  static const struct allocator_block blocks[] = {{&room[0], 5, true}, {&room[0], 5, true}};
  bool answer = allocator_are_apart(blocks, 0);
  size_t failure_count = unit_test_report(SUBJECT, "an empty list", answer);
  answer = allocator_are_apart(blocks, 1);
  failure_count += unit_test_report(SUBJECT, "a single written block", answer);
  answer = allocator_are_apart(blocks, 2);
  failure_count += unit_test_report(SUBJECT, "one written block twice", !answer);
  answer = allocator_are_apart(NULL, 0);
  failure_count += unit_test_report(SUBJECT, "NULL with no block", answer);
  answer = allocator_are_apart(NULL, 1);
  return failure_count + unit_test_report(SUBJECT, "NULL with a block, of which nobody knows anything", !answer);
}

/**
 * Check numbers of blocks that no list can have. The two blocks here are apart, so only the number
 * can be the reason for a no.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t check_impossible_counts(void) {
  static const struct allocator_block blocks[] = {{&room[0], 5, true}, {&room[5], 5, true}};
  bool answer = allocator_are_apart(blocks, 2);
  size_t failure_count = unit_test_report(SUBJECT, "two blocks behind each other", answer);
  answer = allocator_are_apart(blocks, (size_t)(3 - 4));
  failure_count += unit_test_report(SUBJECT, "a number of blocks that went below 0", !answer);
  answer = allocator_are_apart(blocks, PTRDIFF_MAX / sizeof(blocks[0]) + 1);
  return failure_count + unit_test_report(SUBJECT, "one block more than any list has", !answer);
}

/**
 * Give one of the small blocks.
 *
 * @param size_t number
 *   Its number, below SMALL_BLOCKS.
 *
 * @return struct allocator_block
 *   The block.
 */
static struct allocator_block small_block(size_t number) {
  size_t start = number % SMALL_STARTS;
  size_t size = (number / SMALL_STARTS) % (SMALL_SIZE + 1);
  bool is_written = (number >= SMALL_BLOCKS / 2);
  return (struct allocator_block){.start = &room[start], .size = size, .is_written = is_written};
}

/**
 * Tell whether one byte of the room belongs to several blocks, and one of them is written.
 *
 * @param const struct allocator_block *blocks
 *   LIST_SIZE blocks.
 * @param size_t place
 *   The place of the byte in the room.
 *
 * @return bool
 *   True when it does.
 */
static bool is_byte_in_danger(const struct allocator_block *blocks, size_t place) {
  size_t block_count = 0;
  size_t written_count = 0;
  for (size_t i = 0; i < LIST_SIZE; i++) {
    const unsigned char *start = blocks[i].start;
    for (size_t k = 0; k < blocks[i].size; k++) {
      if (&start[k] == &room[place]) {
        block_count++;
        written_count += blocks[i].is_written;
      }
    }
  }
  return block_count > 1 && written_count > 0;
}

/**
 * Search the room, one byte after the other, for one that a written block shares.
 *
 * @param const struct allocator_block *blocks
 *   LIST_SIZE blocks.
 *
 * @return bool
 *   True when there is none.
 */
static bool search_room(const struct allocator_block *blocks) {
  for (size_t place = 0; place < SMALL_ROOM; place++) {
    if (is_byte_in_danger(blocks, place)) {
      return false;
    }
  }
  return true;
}

/**
 * Compare all lists of three small blocks with the search. That is each order of each three,
 * too.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t check_all_lists(void) {
  size_t wrong_count = 0;
  for (size_t number = 0; number < (size_t)SMALL_BLOCKS * SMALL_BLOCKS * SMALL_BLOCKS; number++) {
    const struct allocator_block blocks[LIST_SIZE] = {
      small_block(number % SMALL_BLOCKS),
      small_block((number / SMALL_BLOCKS) % SMALL_BLOCKS),
      small_block(number / SMALL_BLOCKS / SMALL_BLOCKS),
    };
    bool answer = allocator_are_apart(blocks, LIST_SIZE);
    bool expected = search_room(blocks);
    wrong_count += (answer == expected) ? 0 : 1;
  }
  return unit_test_report(SUBJECT, "all lists of three small blocks, compared byte by byte", wrong_count == 0);
}

/**
 * Describe arrays of another type, and compare each field. The two items have other bytes than a
 * double, and than each other.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t check_items(void) {
  static const bool flags[7];
  static const struct block_list entries[2];
  struct allocator_block read = allocator_read_items(flags, 7, sizeof(flags[0]));
  struct allocator_block written = allocator_written_items(entries, 2, sizeof(entries[0]));
  struct allocator_block none = allocator_read_items(NULL, 7, sizeof(flags[0]));
  struct allocator_block empty = allocator_written_items(entries, 0, sizeof(entries[0]));
  struct allocator_block large_read = allocator_read_items(entries, SIZE_MAX / sizeof(entries[0]) + 1, sizeof(entries[0]));
  struct allocator_block large_written = allocator_written_items(entries, SIZE_MAX / sizeof(entries[0]) + 1, sizeof(entries[0]));
  bool is_read_right = read.start == flags && read.size == sizeof(flags) && !read.is_written;
  bool is_written_right = written.start == entries && written.size == sizeof(entries) && written.is_written;
  size_t failure_count = unit_test_report("allocator_read_items()", "seven flags, which are only read", is_read_right);
  failure_count += unit_test_report("allocator_written_items()", "two structs, which are written", is_written_right);
  failure_count += unit_test_report("allocator_read_items()", "flags that were left out", none.start == NULL && !none.is_written);
  failure_count += unit_test_report("allocator_written_items()", "no struct", empty.start == entries && empty.size == 0 && empty.is_written);
  failure_count += unit_test_report("allocator_read_items()", "a number of structs whose bytes don't fit", large_read.size == SIZE_MAX);
  return failure_count + unit_test_report("allocator_written_items()", "a number of structs whose bytes don't fit", large_written.size == SIZE_MAX);
}

/**
 * Describe arrays of double, and compare each field.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t check_doubles(void) {
  static const double values[6];
  struct allocator_block read = allocator_read_doubles(values, 3);
  struct allocator_block written = allocator_written_doubles(values + 2, 4);
  struct allocator_block none = allocator_written_doubles(NULL, 3);
  struct allocator_block large_read = allocator_read_doubles(values, SIZE_MAX / sizeof(double) + 1);
  struct allocator_block large_written = allocator_written_doubles(values, SIZE_MAX / sizeof(double) + 1);
  bool is_read_right = read.start == values && read.size == 3 * sizeof(double) && !read.is_written;
  bool is_written_right = written.start == values + 2 && written.size == 4 * sizeof(double) && written.is_written;
  size_t failure_count = unit_test_report("allocator_read_doubles()", "three values, which are only read", is_read_right);
  failure_count += unit_test_report("allocator_written_doubles()", "four values, which are written", is_written_right);
  failure_count += unit_test_report("allocator_written_doubles()", "an array that was left out", none.start == NULL && none.is_written);
  failure_count += unit_test_report("allocator_read_doubles()", "a number whose bytes don't fit", large_read.size == SIZE_MAX);
  return failure_count + unit_test_report("allocator_written_doubles()", "a number whose bytes don't fit", large_written.size == SIZE_MAX);
}

/**
 * Check lists of arrays of double that share one value, or none.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t check_lists_of_doubles(void) {
  static const double values[6];
  const struct allocator_block shared[] = {allocator_read_doubles(values, 3), allocator_written_doubles(values + 2, 4)};
  const struct allocator_block beside[] = {allocator_read_doubles(values, 2), allocator_written_doubles(values + 2, 4)};
  bool is_shared_refused = !allocator_are_apart(shared, 2);
  bool is_beside_right = allocator_are_apart(beside, 2);
  size_t failure_count = unit_test_report(SUBJECT, "two arrays of double that share one value", is_shared_refused);
  return failure_count + unit_test_report(SUBJECT, "two arrays of double side by side", is_beside_right);
}

/** {@inheritdoc} */
size_t run_apart_unit_tests(void) {
  size_t failure_count = check_lists();
  failure_count += check_counts();
  failure_count += check_impossible_counts();
  failure_count += check_all_lists();
  failure_count += check_items();
  failure_count += check_doubles();
  failure_count += check_lists_of_doubles();
  return failure_count;
}
