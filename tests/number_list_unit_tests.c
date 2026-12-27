#include <stdint.h>
#include <stdlib.h>
#include <prng.h>
#include <test.h>
#include "../include/allocator_counter.h"
#include "../src/number_list.h"
#include "chosen_allocator.h"
#include "number_list_unit_tests.h"

/**
 * How many numbers a list gets, and how many different ones there can be. The memory of
 * a list has room for 16 numbers, then for 32, for 64, and so on.
 */
#define NUMBER_COUNT 1000
#define LARGEST_NUMBER 300

/**
 * Put numbers at the end of a list.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_add(void) {
  struct allocator_number_list list;
  const struct allocator *plain = plain_allocator();
  allocator_number_list_start(&list);
  int failed_count = 0;
  for (size_t i = 0; i < NUMBER_COUNT; i++) {
    failed_count += allocator_number_list_add(&list, 3 * i, plain);
  }
  size_t wrong_count = 0;
  for (size_t i = 0; i < list.count; i++) {
    wrong_count += list.numbers[i] != 3 * i;
  }
  int failure_count = unit_test_report("a list of numbers", failed_count == 0 && list.count == NUMBER_COUNT && wrong_count == 0, "each one stands behind the one before");
  allocator_number_list_free(&list, plain);
  failure_count += unit_test_report("a list of numbers", list.numbers == NULL && list.count == 0 && list.capacity == 0, "it is empty after its memory went back");
  allocator_number_list_free(&list, plain);
  return failure_count;
}

/**
 * Put random numbers into a sorted list, most of them more than once.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_insert(void) {
  struct allocator_number_list list;
  const struct allocator *plain = plain_allocator();
  allocator_number_list_start(&list);
  int is_there[LARGEST_NUMBER + 1] = {0};
  int failed_count = 0;
  for (size_t i = 0; i < NUMBER_COUNT; i++) {
    size_t number = (size_t)(prng_child_seed(1, i) % (LARGEST_NUMBER + 1));
    is_there[number] = 1;
    failed_count += allocator_number_list_insert(&list, number, plain);
  }
  size_t place = 0;
  size_t wrong_count = 0;
  for (size_t number = 0; number <= LARGEST_NUMBER; number++) {
    if (is_there[number] == 1) {
      wrong_count += place >= list.count || list.numbers[place] != number;
      place++;
    }
  }
  int is_right = failed_count == 0 && wrong_count == 0 && place == list.count;
  allocator_number_list_free(&list, plain);
  return unit_test_report("a sorted list of numbers", is_right, "each number stands there once, from the smallest to the largest");
}

/**
 * Add up a list without a number, and one with a few.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_sum(void) {
  struct allocator_number_list list;
  const struct allocator *plain = plain_allocator();
  allocator_number_list_start(&list);
  size_t empty_sum = allocator_number_list_sum(&list);
  int failed_count = allocator_number_list_add(&list, 5, plain);
  failed_count += allocator_number_list_add(&list, 0, plain);
  failed_count += allocator_number_list_add(&list, 300, plain);
  size_t sum = allocator_number_list_sum(&list);
  allocator_number_list_free(&list, plain);
  int failure_count = unit_test_report("the sum of a list", empty_sum == 0, "0 without a number");
  failure_count += unit_test_report("the sum of a list", failed_count == 0 && sum == 305, "5, 0 and 300 are 305");
  return failure_count;
}

/**
 * Fill a list whose source has no memory for more.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_no_memory(void) {
  struct allocator_counter counter;
  struct allocator_number_list list;
  const struct allocator *plain = plain_allocator();
  int start_status = allocator_counter_start(&counter, plain);
  struct allocator functions = allocator_counter_functions(&counter);
  allocator_number_list_start(&list);
  allocator_counter_fail_once(&counter, 1);
  int first_status = allocator_number_list_add(&list, 5, &functions);
  int is_empty = list.count == 0 && list.numbers == NULL;
  int failure_count = unit_test_report("a list without memory", start_status == 0 && first_status == 1 && is_empty, "the first number is refused");

  int failed_count = 0;
  while (list.count < 64 && failed_count == 0) {
    failed_count += allocator_number_list_insert(&list, 2 * list.count, &functions);
  }
  allocator_counter_fail_once(&counter, 1);
  int insert_status = allocator_number_list_insert(&list, 1, &functions);
  int same_status = allocator_number_list_insert(&list, 126, &functions);
  int is_same = list.count == 64 && list.numbers[1] == 2 && list.numbers[63] == 126;
  failure_count += unit_test_report("a list without memory", failed_count == 0 && insert_status == 1 && is_same, "a number that needs more room is refused, and the list is as it was");
  failure_count += unit_test_report("a list without memory", same_status == 0, "a number that is there already needs none");
  allocator_number_list_free(&list, &functions);

  // A list this large can't be: its memory would have more bytes than there are.
  struct allocator_number_list largest = {NULL, SIZE_MAX / 2, SIZE_MAX / 2};
  size_t call_count = allocator_counter_calls(&counter);
  int largest_status = allocator_number_list_add(&largest, 1, &functions);
  size_t last_call_count = allocator_counter_calls(&counter);
  size_t block_count = allocator_counter_blocks(&counter);
  failure_count += unit_test_report("the largest list", largest_status == 1 && last_call_count == call_count, "the source is never asked");
  failure_count += unit_test_report("a list without memory", block_count == 0, "nothing is left");
  return failure_count;
}

/** {@inheritdoc} */
int run_number_list_unit_tests(void) {
  int failure_count = test_add();
  failure_count += test_insert();
  failure_count += test_sum();
  failure_count += test_no_memory();
  if (failure_count > 0) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
