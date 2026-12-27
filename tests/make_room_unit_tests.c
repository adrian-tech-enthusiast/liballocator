/**
 * @file make_room_unit_tests.c
 * @brief An array that grows item by item: its steps, its values, and what is refused.
 */

#include <stdint.h>
#include <stdlib.h>
#include <test.h>
#include "../include/allocator.h"
#include "../include/allocator_counter.h"
#include "chosen_allocator.h"
#include "make_room_unit_tests.h"

/**
 * How many items the array gets, and what its capacity is then: 16, doubled six times.
 */
#define ITEM_COUNT 1000
#define LAST_CAPACITY 1024
#define REQUEST_COUNT 7

/**
 * Add numbers to an array until one finds no room.
 *
 * @param size_t *numbers
 *   The array, or NULL.
 * @param size_t *count
 *   The number of items in it, which rises.
 * @param size_t *capacity
 *   How many it has room for, which rises too.
 *
 * @return size_t*
 *   The array, with ITEM_COUNT numbers or as many as had room: each one is three times
 *   its index.
 */
static size_t *add_numbers(size_t *numbers, size_t *count, size_t *capacity) {
  size_t *array = numbers;
  while (*count < ITEM_COUNT) {
    size_t *larger_array = allocator_make_room(array, *count, capacity, sizeof(*array));
    if (larger_array == NULL) {
      return array;
    }
    array = larger_array;
    array[*count] = 3 * *count;
    *count += 1;
  }
  return array;
}

/**
 * Count the numbers of an array that aren't three times their index.
 *
 * @param const size_t *numbers
 *   The array, or NULL when the count is 0.
 * @param size_t count
 *   How many numbers it has.
 *
 * @return size_t
 *   The number of wrong ones.
 */
static size_t count_wrong_numbers(const size_t *numbers, size_t count) {
  size_t wrong_count = 0;
  for (size_t i = 0; i < count; i++) {
    wrong_count += numbers[i] != 3 * i;
  }
  return wrong_count;
}

/**
 * Let an array grow to its last item, and count the requests for memory.
 *
 * @param const struct allocator_counter *counter
 *   The counter, which is chosen.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_growth(const struct allocator_counter *counter) {
  size_t count = 0;
  size_t capacity = 0;
  size_t calls_before = allocator_counter_calls(counter);
  size_t *numbers = add_numbers(NULL, &count, &capacity);
  size_t call_count = allocator_counter_calls(counter) - calls_before;
  size_t wrong_count = count_wrong_numbers(numbers, count);
  allocator_free(numbers);
  int failure_count = unit_test_report("an array that grows", count == ITEM_COUNT && wrong_count == 0, "each number is where it was put");
  failure_count += unit_test_report("an array that grows", capacity == LAST_CAPACITY && call_count == REQUEST_COUNT, "it doubles from 16 to 1024, with one request each time");
  return failure_count;
}

/**
 * Let each request for more memory fail once, and go on after it.
 *
 * @param struct allocator_counter *counter
 *   The counter, which is chosen.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_no_memory(struct allocator_counter *counter) {
  size_t *numbers = NULL;
  size_t count = 0;
  size_t capacity = 0;
  size_t wrong_count = 0;
  for (size_t i = 0; i < REQUEST_COUNT; i++) {
    size_t old_capacity = capacity;
    allocator_counter_fail_once(counter, 1);
    numbers = add_numbers(numbers, &count, &capacity);
    wrong_count += capacity != old_capacity || count != old_capacity;
    wrong_count += count_wrong_numbers(numbers, count);

    // One more item finds room now, and the array is full again at the next request.
    size_t *larger_array = allocator_make_room(numbers, count, &capacity, sizeof(*numbers));
    wrong_count += larger_array == NULL;
    numbers = (larger_array != NULL) ? larger_array : numbers;
  }
  numbers = add_numbers(numbers, &count, &capacity);
  wrong_count += count_wrong_numbers(numbers, count);
  allocator_free(numbers);
  return unit_test_report("an array that grows", wrong_count == 0 && count == ITEM_COUNT, "without memory, it stays as it was, and can grow later");
}

/**
 * What allocator_make_room() has to refuse.
 */
struct refused_array {

  /**
   * What is wrong with it.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * 1 when there is an array; 0 for NULL.
   *
   * @var int has_block.
   */
  int has_block;

  /**
   * The number of items.
   *
   * @var size_t count.
   */
  size_t count;

  /**
   * The capacity.
   *
   * @var size_t capacity.
   */
  size_t capacity;

  /**
   * The size of an item.
   *
   * @var size_t size.
   */
  size_t size;
};

/**
 * The arrays that are refused.
 */
static const struct refused_array refused_arrays[] = {
  {"items of 0 bytes", 1, 1, 2, 0},
  {"more items than room", 1, 3, 2, 4},
  {"an array without its capacity", 1, 0, 0, 4},
  {"a capacity without an array", 0, 0, 2, 4},
  {"items without an array", 0, 1, 0, 4},
  {"twice the capacity would go round to 16", 1, SIZE_MAX / 2 + 9, SIZE_MAX / 2 + 9, 1},
  {"twice the capacity fits, and its bytes don't", 1, SIZE_MAX / 4, SIZE_MAX / 4, 4},
};

/**
 * Hand in each array that is refused.
 *
 * @param const struct allocator_counter *counter
 *   The counter, which is chosen.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_refusals(const struct allocator_counter *counter) {
  int number = 0;
  int failure_count = 0;
  size_t calls_before = allocator_counter_calls(counter);
  for (size_t i = 0; i < sizeof(refused_arrays) / sizeof(refused_arrays[0]); i++) {
    const struct refused_array *test = &refused_arrays[i];
    size_t capacity = test->capacity;
    void *block = (test->has_block == 1) ? &number : NULL;
    void *answer = allocator_make_room(block, test->count, &capacity, test->size);
    failure_count += unit_test_report("allocator_make_room() refuses", answer == NULL && capacity == test->capacity, test->name);
  }
  void *answer = allocator_make_room(&number, 0, NULL, 4);
  size_t call_count = allocator_counter_calls(counter) - calls_before;
  failure_count += unit_test_report("allocator_make_room() refuses", answer == NULL, "no place for the capacity");
  failure_count += unit_test_report("allocator_make_room() refuses", call_count == 0, "nobody is asked for memory");
  return failure_count;
}

/** {@inheritdoc} */
int run_make_room_unit_tests(void) {
  struct allocator_counter counter;
  const struct allocator *plain = plain_allocator();
  int start_status = allocator_counter_start(&counter, plain);
  struct allocator counting = allocator_counter_functions(&counter);
  choose_allocator(&counting);
  int failure_count = unit_test_report("the counter", start_status == 0, "it starts");
  failure_count += test_growth(&counter);
  failure_count += test_no_memory(&counter);
  failure_count += test_refusals(&counter);
  size_t block_count = allocator_counter_blocks(&counter);
  failure_count += unit_test_report("an array that grows", block_count == 0, "nothing is left");
  choose_allocator(NULL);
  if (failure_count > 0) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
