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

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <test.h>
#include "../include/allocator.h"
#include "apart_unit_tests.h"

/**
 * The function that these tests check.
 */
#define SUBJECT "allocator_blocks_are_apart()"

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
   * 1 when no written block shares a byte; otherwise 0.
   *
   * @var int expected.
   */
  int expected;
};

/**
 * The lists. The blocks of the first one touch each other. The sizes differ, so that mixing
 * them up shows.
 */
static const struct block_list lists[] = {
  {"three written blocks side by side", {{&room[0], 5, 1}, {&room[5], 7, 1}, {&room[12], 3, 1}}, 1},
  {"three blocks in one place that are only read", {{&room[4], 5, 0}, {&room[4], 5, 0}, {&room[4], 5, 0}}, 1},
  {"the first block written, and the second one read there", {{&room[0], 5, 1}, {&room[4], 7, 0}, {&room[12], 3, 0}}, 0},
  {"the first block read, and the second one written there", {{&room[0], 5, 0}, {&room[4], 7, 1}, {&room[12], 3, 0}}, 0},
  {"the first block written, and the third one read there", {{&room[0], 5, 1}, {&room[12], 7, 0}, {&room[4], 3, 0}}, 0},
  {"the first block read, and the third one written there", {{&room[0], 5, 0}, {&room[12], 7, 0}, {&room[4], 3, 1}}, 0},
  {"the second block written, and the third one read there", {{&room[0], 3, 0}, {&room[12], 5, 1}, {&room[16], 7, 0}}, 0},
  {"the second block read, and the third one written there", {{&room[0], 3, 0}, {&room[12], 5, 0}, {&room[16], 7, 1}}, 0},
  {"two written blocks with a byte in common", {{&room[0], 3, 0}, {&room[12], 5, 1}, {&room[16], 7, 1}}, 0},
  {"two read blocks with a byte in common, and a written one far away", {{&room[0], 5, 0}, {&room[4], 7, 0}, {&room[16], 3, 1}}, 1},
  {"a written block that was left out, whatever its size is", {{&room[0], 5, 1}, {NULL, SIZE_MAX, 1}, {&room[12], 3, 1}}, 1},
  {"two written blocks that were left out", {{NULL, 5, 1}, {&room[0], 5, 1}, {NULL, 5, 1}}, 1},
  {"an empty written block inside another one", {{&room[0], 5, 1}, {&room[2], 0, 1}, {&room[12], 3, 1}}, 1},
  {"a first block that is written with 2 in place of 1", {{&room[0], 5, 2}, {&room[4], 7, 0}, {&room[12], 3, 0}}, 0},
  {"a second block that is written with -1 in place of 1", {{&room[0], 5, 0}, {&room[4], 7, -1}, {&room[12], 3, 0}}, 0},
  {"a size that didn't fit, and a written block behind the start", {{&room[4], SIZE_MAX, 0}, {&room[12], 5, 1}, {NULL, 0, 0}}, 0},
};

/**
 * Check each list with a name.
 *
 * @return int
 *   The number of tests that failed.
 */
static int check_lists(void) {
  int failure_count = 0;
  for (size_t i = 0; i < sizeof(lists) / sizeof(lists[0]); i++) {
    int answer = allocator_blocks_are_apart(lists[i].blocks, LIST_SIZE);
    failure_count += unit_test_report(SUBJECT, answer == lists[i].expected, lists[i].name);
  }
  return failure_count;
}

/**
 * Check shorter lists, and no list. The two blocks here are written in one place, so a number
 * below 2 has to end the list before it.
 *
 * @return int
 *   The number of tests that failed.
 */
static int check_counts(void) {
  static const struct allocator_block blocks[] = {{&room[0], 5, 1}, {&room[0], 5, 1}};
  int answer = allocator_blocks_are_apart(blocks, 0);
  int failure_count = unit_test_report(SUBJECT, answer == 1, "an empty list");
  answer = allocator_blocks_are_apart(blocks, 1);
  failure_count += unit_test_report(SUBJECT, answer == 1, "a single written block");
  answer = allocator_blocks_are_apart(blocks, 2);
  failure_count += unit_test_report(SUBJECT, answer == 0, "one written block twice");
  answer = allocator_blocks_are_apart(NULL, 0);
  failure_count += unit_test_report(SUBJECT, answer == 1, "NULL with no block");
  answer = allocator_blocks_are_apart(NULL, 1);
  return failure_count + unit_test_report(SUBJECT, answer == 0, "NULL with a block, of which nobody knows anything");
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
  int is_written = (number < SMALL_BLOCKS / 2) ? 0 : 1;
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
 * @return int
 *   1 when it does; otherwise 0.
 */
static int is_byte_in_danger(const struct allocator_block *blocks, size_t place) {
  int block_count = 0;
  int written_count = 0;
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
 * @return int
 *   1 when there is none; otherwise 0.
 */
static int search_room(const struct allocator_block *blocks) {
  for (size_t place = 0; place < SMALL_ROOM; place++) {
    if (is_byte_in_danger(blocks, place)) {
      return 0;
    }
  }
  return 1;
}

/**
 * Compare all lists of three small blocks with the search. That is each order of each three,
 * too.
 *
 * @return int
 *   The number of tests that failed.
 */
static int check_all_lists(void) {
  int wrong_count = 0;
  for (size_t number = 0; number < (size_t)SMALL_BLOCKS * SMALL_BLOCKS * SMALL_BLOCKS; number++) {
    const struct allocator_block blocks[LIST_SIZE] = {
      small_block(number % SMALL_BLOCKS),
      small_block((number / SMALL_BLOCKS) % SMALL_BLOCKS),
      small_block(number / SMALL_BLOCKS / SMALL_BLOCKS),
    };
    int answer = allocator_blocks_are_apart(blocks, LIST_SIZE);
    int expected = search_room(blocks);
    wrong_count += (answer == expected) ? 0 : 1;
  }
  return unit_test_report(SUBJECT, wrong_count == 0, "all lists of three small blocks, compared byte by byte");
}

/** {@inheritdoc} */
int run_apart_unit_tests(void) {
  int failure_count = check_lists();
  failure_count += check_counts();
  failure_count += check_all_lists();
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
