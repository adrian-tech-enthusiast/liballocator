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
 * @file strict_mistakes_unit_tests.c
 * @brief The tests of every mistake that the strict allocator finds.
 */

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <test.h>
#include "../include/allocator_strict.h"
#include "kind_allocator.h"
#include "strict_mistakes_unit_tests.h"

/**
 * How many bytes of freed blocks are kept back: more than all blocks have.
 */
#define KEPT_SIZE 100000

/**
 * A program with a mistake.
 */
struct mistake_case {

  /**
   * What it does wrong.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The program. It gives true when its result looks right. The last
   * parameter gets the block of the mistake.
   *
   * @var bool (*run)(const struct allocator *functions, const void **wrong_block).
   */
  bool (*run)(const struct allocator *functions, const void **wrong_block);

  /**
   * What the strict allocator has to tell. ALLOCATOR_NO_MISTAKE: nothing, but the
   * result has to be wrong then.
   *
   * @var enum allocator_mistake mistake.
   */
  enum allocator_mistake mistake;

  /**
   * The size of the block in the finding.
   *
   * @var size_t size.
   */
  size_t size;

  /**
   * The request in the finding.
   *
   * @var size_t request_number.
   */
  size_t request_number;
};

/**
 * What the strict allocator told.
 */
struct findings {

  /**
   * How many times it told something.
   *
   * @var size_t count.
   */
  size_t count;

  /**
   * The last finding.
   *
   * @var struct allocator_finding last.
   */
  struct allocator_finding last;
};

/**
 * Remember a finding.
 *
 * @param const struct allocator_finding *finding
 *   The finding.
 * @param void *context
 *   The struct findings.
 */
static void remember_finding(const struct allocator_finding *finding, void *context) {
  struct findings *findings = context;
  findings->count++;
  findings->last = *finding;
}

/**
 * Read through a pointer from before a new size.
 *
 * @param const struct allocator *functions
 *   Where the block comes from.
 * @param size_t size
 *   The new size of a block that had 16 bytes.
 *
 * @return bool
 *   True when the old bytes are still there.
 */
static bool read_old_pointer(const struct allocator *functions, size_t size) {
  unsigned char *old_block = functions->allocate(16, functions->context);
  if (old_block == NULL) {
    return false;
  }
  old_block[0] = 7;
  unsigned char *new_block = functions->resize(old_block, size, functions->context);
  if (new_block == NULL) {
    return false;
  }
  bool is_right = old_block[0] == 7 && new_block[0] == 7;
  functions->release(new_block, functions->context);
  return is_right;
}

/**
 * Read through an old pointer after a block grew.
 *
 * @param const struct allocator *functions
 *   Where the blocks come from.
 * @param const void **wrong_block
 *   Not used: there is no finding.
 *
 * @return bool
 *   True when the result looks right.
 */
static bool read_after_growth(const struct allocator *functions, const void **wrong_block) {
  (void)wrong_block;
  return read_old_pointer(functions, 17);
}

/**
 * Read through an old pointer after a block shrank.
 *
 * @param const struct allocator *functions
 *   Where the blocks come from.
 * @param const void **wrong_block
 *   Not used: there is no finding.
 *
 * @return bool
 *   True when the result looks right.
 */
static bool read_after_shrinking(const struct allocator *functions, const void **wrong_block) {
  (void)wrong_block;
  return read_old_pointer(functions, 15);
}

/**
 * Read through an old pointer after a block got the size that it had.
 *
 * @param const struct allocator *functions
 *   Where the blocks come from.
 * @param const void **wrong_block
 *   Not used: there is no finding.
 *
 * @return bool
 *   True when the result looks right.
 */
static bool read_after_same_size(const struct allocator *functions, const void **wrong_block) {
  (void)wrong_block;
  return read_old_pointer(functions, 16);
}

/**
 * Add three numbers, of which only two were set.
 *
 * @param const struct allocator *functions
 *   Where the blocks come from.
 * @param const void **wrong_block
 *   Not used: there is no finding.
 *
 * @return bool
 *   True when the result looks right.
 */
static bool add_unset_double(const struct allocator *functions, const void **wrong_block) {
  (void)wrong_block;
  double *numbers = functions->allocate(3 * sizeof(double), functions->context);
  if (numbers == NULL) {
    return false;
  }
  numbers[0] = 1.0;
  numbers[1] = 2.0;
  double sum = numbers[0] + numbers[1] + numbers[2];
  functions->release(numbers, functions->context);
  return sum > 2.5 && sum < 3.5;
}

/**
 * Add numbers that nobody set with a float, which has only four bytes.
 *
 * @param const struct allocator *functions
 *   Where the blocks come from.
 * @param const void **wrong_block
 *   Not used: there is no finding.
 *
 * @return bool
 *   True when the result looks right.
 */
static bool add_unset_float(const struct allocator *functions, const void **wrong_block) {
  (void)wrong_block;
  float *numbers = functions->allocate(3 * sizeof(float), functions->context);
  if (numbers == NULL) {
    return false;
  }
  numbers[0] = 1.0F;
  numbers[1] = 2.0F;
  float sum = numbers[0] + numbers[1] + numbers[2];
  functions->release(numbers, functions->context);
  return sum > 2.5F && sum < 3.5F;
}

/**
 * Make a block larger, and count on zeros in its new part.
 *
 * @param const struct allocator *functions
 *   Where the blocks come from.
 * @param const void **wrong_block
 *   Not used: there is no finding.
 *
 * @return bool
 *   True when the result looks right.
 */
static bool read_unset_after_growth(const struct allocator *functions, const void **wrong_block) {
  (void)wrong_block;
  int *numbers = functions->allocate(2 * sizeof(int), functions->context);
  if (numbers == NULL) {
    return false;
  }
  numbers[0] = 1;
  numbers[1] = 2;
  int *more_numbers = functions->resize(numbers, 3 * sizeof(int), functions->context);
  if (more_numbers == NULL) {
    return false;
  }
  bool is_right = more_numbers[0] == 1 && more_numbers[1] == 2 && more_numbers[2] == 0;
  functions->release(more_numbers, functions->context);
  return is_right;
}

/**
 * Read a block that was freed.
 *
 * @param const struct allocator *functions
 *   Where the blocks come from.
 * @param const void **wrong_block
 *   Not used: there is no finding.
 *
 * @return bool
 *   True when the result looks right.
 */
static bool read_after_free(const struct allocator *functions, const void **wrong_block) {
  (void)wrong_block;
  unsigned char *block = functions->allocate(40, functions->context);
  if (block == NULL) {
    return false;
  }
  block[39] = 7;
  functions->release(block, functions->context);
  return block[39] == 7;
}

/**
 * Write into a block that was freed.
 *
 * @param const struct allocator *functions
 *   Where the blocks come from.
 * @param const void **wrong_block
 *   Gets the block of the mistake.
 *
 * @return bool
 *   True when the result looks right.
 */
static bool write_after_free(const struct allocator *functions, const void **wrong_block) {
  unsigned char *block = functions->allocate(40, functions->context);
  if (block == NULL) {
    return false;
  }
  functions->release(block, functions->context);
  block[20] = 1;
  *wrong_block = block;
  return true;
}

/**
 * Write through a pointer from before a new size.
 *
 * @param const struct allocator *functions
 *   Where the blocks come from.
 * @param const void **wrong_block
 *   Gets the block of the mistake.
 *
 * @return bool
 *   True when the result looks right.
 */
static bool write_old_pointer(const struct allocator *functions, const void **wrong_block) {
  unsigned char *old_block = functions->allocate(40, functions->context);
  if (old_block == NULL) {
    return false;
  }
  unsigned char *new_block = functions->resize(old_block, 80, functions->context);
  if (new_block == NULL) {
    return false;
  }
  old_block[0] = 1;
  functions->release(new_block, functions->context);
  *wrong_block = old_block;
  return true;
}

/**
 * Copy a text without room for the 0 at its end.
 *
 * @param const struct allocator *functions
 *   Where the blocks come from.
 * @param const void **wrong_block
 *   Gets the block of the mistake.
 *
 * @return bool
 *   True when the result looks right.
 */
static bool write_behind(const struct allocator *functions, const void **wrong_block) {
  char *text = functions->allocate(5, functions->context);
  if (text == NULL) {
    return false;
  }
  memcpy(text, "hello", 6);
  int difference = strcmp(text, "hello");
  functions->release(text, functions->context);
  *wrong_block = text;
  return difference == 0;
}

/**
 * Write one byte before a block.
 *
 * @param const struct allocator *functions
 *   Where the blocks come from.
 * @param const void **wrong_block
 *   Gets the block of the mistake.
 *
 * @return bool
 *   True when the result looks right.
 */
static bool write_before(const struct allocator *functions, const void **wrong_block) {
  unsigned char *block = functions->allocate(13, functions->context);
  if (block == NULL) {
    return false;
  }
  block[-1] = 0;
  functions->release(block, functions->context);
  *wrong_block = block;
  return true;
}

/**
 * Free a block twice.
 *
 * @param const struct allocator *functions
 *   Where the blocks come from.
 * @param const void **wrong_block
 *   Gets the block of the mistake.
 *
 * @return bool
 *   True when the result looks right.
 */
static bool free_twice(const struct allocator *functions, const void **wrong_block) {
  void *block = functions->allocate(30, functions->context);
  if (block == NULL) {
    return false;
  }
  functions->release(block, functions->context);
  functions->release(block, functions->context);
  *wrong_block = block;
  return true;
}

/**
 * Ask for another size of a block that was freed.
 *
 * @param const struct allocator *functions
 *   Where the blocks come from.
 * @param const void **wrong_block
 *   Gets the block of the mistake.
 *
 * @return bool
 *   True when the result looks right.
 */
static bool resize_after_free(const struct allocator *functions, const void **wrong_block) {
  void *first_block = functions->allocate(10, functions->context);
  void *second_block = functions->allocate(30, functions->context);
  if (first_block == NULL || second_block == NULL) {
    return false;
  }
  functions->release(first_block, functions->context);
  functions->release(second_block, functions->context);
  (void)functions->resize(second_block, 60, functions->context); // The call is the mistake, whatever it gives.
  *wrong_block = second_block;
  return true;
}

/**
 * Free an address inside a block.
 *
 * @param const struct allocator *functions
 *   Where the blocks come from.
 * @param const void **wrong_block
 *   Gets the block of the mistake.
 *
 * @return bool
 *   True when the result looks right.
 */
static bool free_inside(const struct allocator *functions, const void **wrong_block) {
  unsigned char *block = functions->allocate(30, functions->context);
  if (block == NULL) {
    return false;
  }
  functions->release(block + 1, functions->context);
  functions->release(block, functions->context);
  *wrong_block = block + 1;
  return true;
}

/**
 * Free something that never was a block, before there is any.
 *
 * @param const struct allocator *functions
 *   Where the blocks come from.
 * @param const void **wrong_block
 *   Gets the block of the mistake.
 *
 * @return bool
 *   True when the result looks right.
 */
static bool free_own_array(const struct allocator *functions, const void **wrong_block) {
  static int numbers[4];
  functions->release(numbers, functions->context);
  *wrong_block = numbers;
  return true;
}

/**
 * Ask for another size of something that never was a block.
 *
 * @param const struct allocator *functions
 *   Where the blocks come from.
 * @param const void **wrong_block
 *   Gets the block of the mistake.
 *
 * @return bool
 *   True when the result looks right.
 */
static bool resize_own_array(const struct allocator *functions, const void **wrong_block) {
  static int numbers[4];
  (void)functions->resize(numbers, 32, functions->context); // The call is the mistake, whatever it gives.
  *wrong_block = numbers;
  return true;
}

/**
 * Forget the second one of three blocks.
 *
 * @param const struct allocator *functions
 *   Where the blocks come from.
 * @param const void **wrong_block
 *   Gets the block of the mistake.
 *
 * @return bool
 *   True when the result looks right.
 */
static bool leave_block(const struct allocator *functions, const void **wrong_block) {
  void *first_block = functions->allocate(10, functions->context);
  const void *second_block = functions->allocate(20, functions->context);
  void *third_block = functions->allocate(30, functions->context);
  if (first_block == NULL || second_block == NULL || third_block == NULL) {
    return false;
  }
  functions->release(first_block, functions->context);
  functions->release(third_block, functions->context);
  *wrong_block = second_block;
  return true;
}

/**
 * Forget a block after it got another size.
 *
 * @param const struct allocator *functions
 *   Where the blocks come from.
 * @param const void **wrong_block
 *   Gets the block of the mistake.
 *
 * @return bool
 *   True when the result looks right.
 */
static bool leave_resized_block(const struct allocator *functions, const void **wrong_block) {
  void *block = functions->allocate(10, functions->context);
  if (block == NULL) {
    return false;
  }
  const void *new_block = functions->resize(block, 25, functions->context);
  *wrong_block = new_block;
  return new_block != NULL;
}

/**
 * Do nothing wrong.
 *
 * @param const struct allocator *functions
 *   Where the blocks come from.
 * @param const void **wrong_block
 *   Not used: there is no mistake.
 *
 * @return bool
 *   True when the result is right.
 */
static bool do_it_right(const struct allocator *functions, const void **wrong_block) {
  (void)wrong_block;
  unsigned char *block = functions->allocate(4, functions->context);
  if (block == NULL) {
    return false;
  }
  memcpy(block, "abc", 4);
  unsigned char *new_block = functions->resize(block, 200, functions->context);
  if (new_block == NULL) {
    return false;
  }
  int difference = memcmp(new_block, "abc", 4);
  functions->release(new_block, functions->context);
  return difference == 0;
}

/**
 * The programs. Those that only read are last.
 */
static const struct mistake_case mistake_cases[] = {
  {"a write into a freed block", write_after_free, ALLOCATOR_WRITTEN_AFTER_FREE, 40, 1},
  {"a write through an old pointer after a new size", write_old_pointer, ALLOCATOR_WRITTEN_AFTER_FREE, 40, 1},
  {"a byte behind a block", write_behind, ALLOCATOR_WRITTEN_BEHIND, 5, 1},
  {"a byte before a block", write_before, ALLOCATOR_WRITTEN_BEFORE, 13, 1},
  {"a block that is freed twice", free_twice, ALLOCATOR_USED_AFTER_FREE, 30, 1},
  {"a new size after the free", resize_after_free, ALLOCATOR_USED_AFTER_FREE, 30, 2},
  {"a free inside a block", free_inside, ALLOCATOR_UNKNOWN_BLOCK, 0, 0},
  {"a free of something that is no block", free_own_array, ALLOCATOR_UNKNOWN_BLOCK, 0, 0},
  {"a new size of something that is no block", resize_own_array, ALLOCATOR_UNKNOWN_BLOCK, 0, 0},
  {"a block that is left", leave_block, ALLOCATOR_BLOCK_LEFT, 20, 2},
  {"a block with a new size that is left", leave_resized_block, ALLOCATOR_BLOCK_LEFT, 25, 2},
  {"an old pointer that is read after a block grew", read_after_growth, ALLOCATOR_NO_MISTAKE, 0, 0},
  {"an old pointer that is read after a block shrank", read_after_shrinking, ALLOCATOR_NO_MISTAKE, 0, 0},
  {"an old pointer that is read after the same size", read_after_same_size, ALLOCATOR_NO_MISTAKE, 0, 0},
  {"a double that was never set", add_unset_double, ALLOCATOR_NO_MISTAKE, 0, 0},
  {"a float that was never set", add_unset_float, ALLOCATOR_NO_MISTAKE, 0, 0},
  {"an int that was never set, after a block grew", read_unset_after_growth, ALLOCATOR_NO_MISTAKE, 0, 0},
  {"a freed block that is read", read_after_free, ALLOCATOR_NO_MISTAKE, 0, 0},
};

/**
 * Compare what the strict allocator told with the mistake of a program.
 *
 * @param const struct mistake_case *test
 *   The program.
 * @param const struct findings *findings
 *   What it told.
 * @param const void *wrong_block
 *   The block of the mistake.
 *
 * @return int
 *   The number of tests that failed.
 */
static int check_finding(const struct mistake_case *test, const struct findings *findings, const void *wrong_block) {
  const struct allocator_finding *finding = &findings->last;
  bool is_same_block = finding->block == wrong_block && finding->size == test->size && finding->request_number == test->request_number;
  int failure_count = unit_test_report("the strict allocator tells it", findings->count == 1 && finding->mistake == test->mistake, test->name);
  failure_count += unit_test_report("the strict allocator names the block", is_same_block, test->name);
  return failure_count;
}

/**
 * Run a program with a kind allocator, which hides its mistake.
 *
 * @param const struct mistake_case *test
 *   The program.
 *
 * @return int
 *   0 when the test passed; otherwise 1.
 */
static int test_kindly(const struct mistake_case *test) {
  struct allocator functions = start_kind_allocator();
  const void *wrong_block = NULL;
  bool is_right = test->run(&functions, &wrong_block);
  return unit_test_report("a kind allocator hides it", is_right, test->name);
}

/**
 * Run a program with the strict allocator, and compare what that tells.
 *
 * @param const struct mistake_case *test
 *   The program.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_strictly(const struct mistake_case *test) {
  struct allocator kind_functions = start_kind_allocator();
  struct allocator_strict strict;
  struct findings findings = {0, {ALLOCATOR_NO_MISTAKE, NULL, 0, 0}};
  enum allocator_status start_status = allocator_strict_start(&strict, KEPT_SIZE, &kind_functions);
  if (start_status != ALLOCATOR_OK) {
    return unit_test_report("the strict allocator starts", 0, test->name);
  }
  allocator_strict_set_report(&strict, remember_finding, &findings);
  struct allocator functions = allocator_strict_functions(&strict);
  const void *wrong_block = NULL;
  bool is_right = test->run(&functions, &wrong_block);
  size_t mistake_count = allocator_strict_finish(&strict);
  if (test->mistake == ALLOCATOR_NO_MISTAKE) {
    return unit_test_report("the strict allocator makes the result wrong", !is_right && mistake_count == 0, test->name);
  }
  int failure_count = unit_test_report("the strict allocator counts it once", mistake_count == 1, test->name);
  return failure_count + check_finding(test, &findings, wrong_block);
}

/**
 * Run a right program with both allocators: the result is the same, and nothing is told.
 *
 * @return int
 *   0 when the test passed; otherwise 1.
 */
static int test_right_program(void) {
  struct allocator kind_functions = start_kind_allocator();
  struct allocator_strict strict;
  enum allocator_status start_status = allocator_strict_start(&strict, KEPT_SIZE, &kind_functions);
  if (start_status != ALLOCATOR_OK) {
    return unit_test_report("a right program", 0, "the strict allocator starts");
  }
  struct allocator functions = allocator_strict_functions(&strict);
  const void *wrong_block = NULL;
  bool is_kindly_right = do_it_right(&kind_functions, &wrong_block);
  bool is_strictly_right = do_it_right(&functions, &wrong_block);
  size_t mistake_count = allocator_strict_finish(&strict);
  bool is_right = is_kindly_right && is_strictly_right;
  return unit_test_report("a right program", is_right && mistake_count == 0, "it is right with both allocators");
}

/** {@inheritdoc} */
int run_strict_mistakes_unit_tests(void) {
  int failure_count = test_right_program();
  for (size_t i = 0; i < sizeof(mistake_cases) / sizeof(mistake_cases[0]); i++) {
    failure_count += test_kindly(&mistake_cases[i]);
    failure_count += test_strictly(&mistake_cases[i]);
  }
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
