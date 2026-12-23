#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <test.h>
#include "../include/allocator.h"
#include "allocator_unit_tests.h"

/**
 * The numbers in the blocks of these tests.
 */
#define NUMBER_COUNT 100

/**
 * One size of a block, and whether the library takes it.
 */
struct size_case {

  /**
   * What is special about the size.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The number of items.
   *
   * @var size_t count.
   */
  size_t count;

  /**
   * The size of one item.
   *
   * @var size_t size.
   */
  size_t size;

  /**
   * 1 when there has to be a block; otherwise 0.
   *
   * @var int is_accepted.
   */
  int is_accepted;
};

/**
 * The sizes. Without the check, each product that is too large would wrap
 * around to 0, 2 or 8 bytes, and there would be a block.
 */
static const struct size_case size_cases[] = {
  {"one byte", 1, 1, 1},
  {"no items", 0, 1, 0},
  {"items of no size", 1, 0, 0},
  {"no items of no size", 0, 0, 0},
  {"a product one above SIZE_MAX", SIZE_MAX / 2 + 1, 2, 0},
  {"the same, the other way around", 2, SIZE_MAX / 2 + 1, 0},
  {"a product a little larger", SIZE_MAX / 2 + 2, 2, 0},
  {"a product far above SIZE_MAX", SIZE_MAX / 8 + 2, 8, 0},
};

/**
 * Write the numbers from 0 on into a block.
 *
 * @param int *numbers
 *   The block.
 * @param int count
 *   How many numbers it holds.
 */
static void write_numbers(int *numbers, int count) {
  for (int i = 0; i < count; i++) {
    numbers[i] = i;
  }
}

/**
 * Tell whether a block still holds what write_numbers() wrote.
 *
 * @param const int *numbers
 *   The block.
 * @param int count
 *   How many numbers to compare.
 *
 * @return int
 *   1 when all of them are right; otherwise 0.
 */
static int has_numbers(const int *numbers, int count) {
  for (int i = 0; i < count; i++) {
    if (numbers[i] != i) {
      return 0;
    }
  }
  return 1;
}

/**
 * Ask for a block of each size, with allocator_allocate() and with
 * allocator_resize().
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_sizes(void) {
  int failure_count = 0;
  size_t case_count = sizeof(size_cases) / sizeof(size_cases[0]);
  for (size_t i = 0; i < case_count; i++) {
    const struct size_case *test = &size_cases[i];
    void *allocated = allocator_allocate(test->count, test->size);
    void *resized = allocator_resize(NULL, test->count, test->size);
    failure_count += unit_test_report("allocator_allocate()", (allocated != NULL) == test->is_accepted, test->name);
    failure_count += unit_test_report("allocator_resize(NULL)", (resized != NULL) == test->is_accepted, test->name);
    allocator_free(allocated);
    allocator_free(resized);
  }
  return failure_count;
}

/**
 * Use a block to its last byte. ASan and Valgrind see one that is too short.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_allocate(void) {
  int *numbers = allocator_allocate(NUMBER_COUNT, sizeof(int));
  if (numbers == NULL) {
    return unit_test_report("allocator_allocate()", 0, "a block for 100 numbers");
  }
  write_numbers(numbers, NUMBER_COUNT);
  int is_right = has_numbers(numbers, NUMBER_COUNT);
  int failure_count = unit_test_report("allocator_allocate()", is_right, "a block for 100 numbers holds them");
  int is_aligned = (uintptr_t)numbers % _Alignof(max_align_t) == 0;
  failure_count += unit_test_report("allocator_allocate()", is_aligned, "a block is aligned for every type");
  allocator_free(numbers);
  return failure_count;
}

/**
 * Make a block larger and smaller, and ask for sizes that are refused.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_resize(void) {
  int *numbers = allocator_allocate(NUMBER_COUNT, sizeof(int));
  if (numbers == NULL) {
    return unit_test_report("allocator_resize()", 0, "a block to resize");
  }
  write_numbers(numbers, NUMBER_COUNT);

  // A size that is refused leaves the block as it was.
  void *empty = allocator_resize(numbers, 0, sizeof(int));
  void *too_large = allocator_resize(numbers, SIZE_MAX / 2 + 2, 2);
  int is_unchanged = has_numbers(numbers, NUMBER_COUNT);
  int failure_count = unit_test_report("allocator_resize()", empty == NULL, "no items are refused");
  failure_count += unit_test_report("allocator_resize()", too_large == NULL, "a product that is too large is refused");
  failure_count += unit_test_report("allocator_resize()", is_unchanged, "the block is as it was after both");

  // Ten times as large: the old numbers are there, and there is room for more.
  int *larger = allocator_resize(numbers, 10 * NUMBER_COUNT, sizeof(int));
  if (larger == NULL) {
    allocator_free(numbers);
    return failure_count + unit_test_report("allocator_resize()", 0, "a larger block");
  }
  int has_kept_all = has_numbers(larger, NUMBER_COUNT);
  failure_count += unit_test_report("allocator_resize()", has_kept_all, "a larger block keeps its numbers");
  write_numbers(larger, 10 * NUMBER_COUNT);

  // Down to 5 numbers.
  int *smaller = allocator_resize(larger, 5, sizeof(int));
  if (smaller == NULL) {
    allocator_free(larger);
    return failure_count + unit_test_report("allocator_resize()", 0, "a smaller block");
  }
  int has_kept_first = has_numbers(smaller, 5);
  failure_count += unit_test_report("allocator_resize()", has_kept_first, "a smaller block keeps the first ones");
  allocator_free(smaller);
  return failure_count;
}

/** {@inheritdoc} */
int run_allocator_unit_tests(void) {
  int failure_count = 0;
  failure_count += test_sizes();
  failure_count += test_allocate();
  failure_count += test_resize();

  // Nothing to compare: the program goes on.
  allocator_free(NULL);
  failure_count += unit_test_report("allocator_free()", 1, "NULL does nothing");
  if (failure_count > 0) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
