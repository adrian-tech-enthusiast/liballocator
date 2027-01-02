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
 * @file arrays_unit_tests.c
 * @brief The arrays of an object, from one list: their values, and what is refused.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <test.h>
#include "../include/allocator.h"
#include "../include/allocator_counter.h"
#include "../include/allocator_job.h"
#include "../include/allocator_strict.h"
#include "arrays_unit_tests.h"
#include "chosen_allocator.h"

/**
 * How many arrays the object has, and how many values each one has.
 */
#define ARRAY_COUNT 4
#define WEIGHT_COUNT 12
#define BIAS_COUNT 3
#define ORDER_COUNT 5
#define RANK_COUNT 7

/**
 * An object with two arrays of each kind.
 */
struct test_network {

  /**
   * The first array of double.
   *
   * @var double *weights.
   */
  double *weights;

  /**
   * The second array of double.
   *
   * @var double *bias.
   */
  double *bias;

  /**
   * The first array of size_t.
   *
   * @var size_t *order.
   */
  size_t *order;

  /**
   * The second array of size_t.
   *
   * @var size_t *ranks.
   */
  size_t *ranks;
};

/**
 * List the arrays of an object.
 *
 * @param struct test_network *network
 *   The object.
 * @param struct allocator_array *arrays_out
 *   Receives ARRAY_COUNT entries.
 */
static void list_arrays(struct test_network *network, struct allocator_array *arrays_out) {
  arrays_out[0] = (struct allocator_array){.doubles = &network->weights, .count = WEIGHT_COUNT};
  arrays_out[1] = (struct allocator_array){.doubles = &network->bias, .count = BIAS_COUNT};
  arrays_out[2] = (struct allocator_array){.sizes = &network->order, .count = ORDER_COUNT};
  arrays_out[3] = (struct allocator_array){.sizes = &network->ranks, .count = RANK_COUNT};
}

/**
 * Tell whether an object has no array.
 *
 * @param const struct test_network *network
 *   The object.
 *
 * @return bool
 *   True when each field is NULL.
 */
static bool is_empty_network(const struct test_network *network) {
  return network->weights == NULL && network->bias == NULL && network->order == NULL && network->ranks == NULL;
}

/**
 * Tell whether an object has all of its arrays, with every value 0.
 *
 * @param const struct test_network *network
 *   The object.
 *
 * @return bool
 *   True when it has.
 */
static bool is_zeroed_network(const struct test_network *network) {
  bool has_doubles = network->weights != NULL && network->bias != NULL;
  bool has_sizes = network->order != NULL && network->ranks != NULL;
  if (!has_doubles || !has_sizes) {
    return false;
  }
  size_t other_count = 0;
  for (size_t i = 0; i < WEIGHT_COUNT; i++) {
    other_count += (network->weights[i] == 0.0) ? 0 : 1;
  }
  for (size_t i = 0; i < BIAS_COUNT; i++) {
    other_count += (network->bias[i] == 0.0) ? 0 : 1;
  }
  for (size_t i = 0; i < ORDER_COUNT; i++) {
    other_count += (network->order[i] == 0) ? 0 : 1;
  }
  for (size_t i = 0; i < RANK_COUNT; i++) {
    other_count += (network->ranks[i] == 0) ? 0 : 1;
  }
  return other_count == 0;
}

/**
 * Make the arrays of an object, write into all of them, and free them.
 *
 * @param const struct allocator_counter *counter
 *   The counter, which is chosen and measures nothing.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_arrays(const struct allocator_counter *counter) {
  struct test_network network;
  struct allocator_array arrays[ARRAY_COUNT];
  list_arrays(&network, arrays);

  // What the fields hold before doesn't matter, so they hold what is no address of a block.
  memset(&network, 0x5a, sizeof(network));
  size_t blocks_before = allocator_counter_blocks(counter);
  enum allocator_status status = allocator_create_arrays(arrays, ARRAY_COUNT);
  size_t block_count = allocator_counter_blocks(counter) - blocks_before;
  bool is_zeroed = is_zeroed_network(&network);
  size_t failure_count = unit_test_report("allocator_create_arrays()", "every array is there, and every value is 0", status == ALLOCATOR_OK && is_zeroed);
  failure_count += unit_test_report("allocator_create_arrays()", "each array is a block of its own", block_count == ARRAY_COUNT);
  if (is_zeroed) {
    memset(network.weights, 1, WEIGHT_COUNT * sizeof(double));
    memset(network.bias, 2, BIAS_COUNT * sizeof(double));
    memset(network.order, 3, ORDER_COUNT * sizeof(size_t));
    memset(network.ranks, 4, RANK_COUNT * sizeof(size_t));
  }
  allocator_free_arrays(arrays, ARRAY_COUNT);
  bool is_empty = is_empty_network(&network);
  block_count = allocator_counter_blocks(counter) - blocks_before;
  failure_count += unit_test_report("allocator_free_arrays()", "every array is freed, and every field is NULL", is_empty && block_count == 0);

  // An object that is destroyed twice, or was never filled, has only NULL.
  allocator_free_arrays(arrays, ARRAY_COUNT);
  allocator_free_arrays(NULL, ARRAY_COUNT);
  block_count = allocator_counter_blocks(counter) - blocks_before;
  failure_count += unit_test_report("allocator_free_arrays()", "a second call frees nothing, and no list neither", block_count == 0);
  return failure_count;
}

/**
 * Make the arrays of an object, and free them.
 *
 * @param void *context
 *   Not used.
 *
 * @return enum allocator_job_result
 *   What happened. It is wrong when an array is there after a failure.
 */
static enum allocator_job_result make_network(void *context) {
  (void)context;
  struct test_network network;
  struct allocator_array arrays[ARRAY_COUNT];
  list_arrays(&network, arrays);
  memset(&network, 0x5a, sizeof(network));
  enum allocator_status status = allocator_create_arrays(arrays, ARRAY_COUNT);
  if (status == ALLOCATOR_NO_MEMORY) {
    return is_empty_network(&network) ? ALLOCATOR_JOB_FAILED : ALLOCATOR_JOB_WRONG;
  }
  bool is_right = status == ALLOCATOR_OK && is_zeroed_network(&network);
  allocator_free_arrays(arrays, ARRAY_COUNT);
  return is_right ? ALLOCATOR_JOB_DONE : ALLOCATOR_JOB_WRONG;
}

/**
 * Let each request for memory fail.
 *
 * @param struct allocator_counter *counter
 *   The counter, which is chosen.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_no_memory(struct allocator_counter *counter) {
  const struct allocator_counter_job job = {.run = make_network, .context = NULL, .request_count = ARRAY_COUNT};
  struct allocator_counter_result result = allocator_counter_fail_both_ways(counter, &job);
  return unit_test_report("allocator_create_arrays() without memory: no array is left, and every field is NULL", result.text, result.is_right);
}

/**
 * The fields that the wrong lists name.
 */
static struct test_network refused_network;

/**
 * A list that is refused. The entries behind the second one are right.
 */
struct refused_arrays {

  /**
   * What is wrong with it.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The answer.
   *
   * @var enum allocator_status status.
   */
  enum allocator_status status;

  /**
   * The second entry; the first one is right, and has the field for the weights.
   *
   * @var struct allocator_array array.
   */
  struct allocator_array array;
};

/**
 * The lists that are refused.
 */
static const struct refused_arrays refused_lists[] = {
  {"an entry without a field", ALLOCATOR_BAD_ARGUMENT, {.count = 3}},
  {"an entry with both fields", ALLOCATOR_BAD_ARGUMENT, {.doubles = &refused_network.bias, .sizes = &refused_network.order, .count = 3}},
  {"an array of double without a value", ALLOCATOR_BAD_ARGUMENT, {.doubles = &refused_network.bias, .count = 0}},
  {"an array of size_t without a value", ALLOCATOR_BAD_ARGUMENT, {.sizes = &refused_network.order, .count = 0}},
  {"a field that stands in two entries", ALLOCATOR_BAD_ARGUMENT, {.doubles = &refused_network.weights, .count = 3}},
  {"a number that allocator_size.h refused", ALLOCATOR_TOO_LARGE, {.doubles = &refused_network.bias, .count = SIZE_MAX}},
  {"one double more than the largest array has", ALLOCATOR_TOO_LARGE, {.doubles = &refused_network.bias, .count = PTRDIFF_MAX / sizeof(double) + 1}},
  {"one size_t more than the largest array has", ALLOCATOR_TOO_LARGE, {.sizes = &refused_network.order, .count = PTRDIFF_MAX / sizeof(size_t) + 1}},
  {"numbers of double whose bytes don't fit", ALLOCATOR_TOO_LARGE, {.doubles = &refused_network.bias, .count = SIZE_MAX / sizeof(double) + 1}},
  {"numbers of size_t whose bytes don't fit", ALLOCATOR_TOO_LARGE, {.sizes = &refused_network.order, .count = SIZE_MAX / sizeof(size_t) + 1}},
};

/**
 * Tell whether each field that a list names is NULL.
 *
 * @param const struct allocator_array *arrays
 *   The list.
 * @param size_t count
 *   The number of arrays.
 *
 * @return bool
 *   True when it is.
 */
static bool are_fields_empty(const struct allocator_array *arrays, size_t count) {
  size_t filled_count = 0;
  for (size_t i = 0; i < count; i++) {
    filled_count += (arrays[i].doubles != NULL && *arrays[i].doubles != NULL) ? 1 : 0;
    filled_count += (arrays[i].sizes != NULL && *arrays[i].sizes != NULL) ? 1 : 0;
  }
  return filled_count == 0;
}

/**
 * Ask for the arrays of each wrong list.
 *
 * @param const struct allocator_counter *counter
 *   The counter, which is chosen.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_wrong_lists(const struct allocator_counter *counter) {
  size_t failure_count = 0;
  size_t calls_before = allocator_counter_calls(counter);
  for (size_t i = 0; i < sizeof(refused_lists) / sizeof(refused_lists[0]); i++) {
    const struct refused_arrays *test = &refused_lists[i];
    double *late_field = NULL;
    struct allocator_array arrays[] = {{.doubles = &refused_network.weights, .count = WEIGHT_COUNT}, test->array, {.doubles = &late_field, .count = 1}};
    size_t array_count = sizeof(arrays) / sizeof(arrays[0]);
    memset(&refused_network, 0x5a, sizeof(refused_network));
    memset(&late_field, 0x5a, sizeof(late_field));
    enum allocator_status status = allocator_create_arrays(arrays, array_count);
    bool is_empty = are_fields_empty(arrays, array_count);
    failure_count += unit_test_report("allocator_create_arrays() refuses, and every field is NULL", test->name, status == test->status && is_empty);
    allocator_free_arrays(arrays, array_count);
  }
  size_t call_count = allocator_counter_calls(counter) - calls_before;
  failure_count += unit_test_report("allocator_create_arrays() refuses", "nobody is asked for memory", call_count == 0);
  return failure_count;
}

/**
 * Give a list a number of entries that went below 0. Nobody knows its fields then, so they stay.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_impossible_lists(void) {
  double value = 1.0;
  double *field = &value;
  const struct allocator_array array = {.doubles = &field, .count = 1};
  size_t most_arrays = PTRDIFF_MAX / sizeof(array);
  enum allocator_status below_status = allocator_create_arrays(&array, (size_t)(3 - 4));
  enum allocator_status above_status = allocator_create_arrays(&array, most_arrays + 1);
  size_t failure_count = unit_test_report("allocator_create_arrays() refuses", "a number of arrays that went below 0, and the field stays", below_status == ALLOCATOR_TOO_LARGE && field == &value);
  failure_count += unit_test_report("allocator_create_arrays() refuses", "one array more than any list has, and the field stays", above_status == ALLOCATOR_TOO_LARGE && field == &value);
  allocator_free_arrays(&array, (size_t)(3 - 4));
  allocator_free_arrays(&array, most_arrays + 1);
  return failure_count + unit_test_report("allocator_free_arrays()", "nothing happens for a number that no list has", field == &value);
}

/**
 * Ask for the arrays of no list, and of a list without an entry.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_empty_lists(void) {
  double value = 1.0;
  double *field = &value;
  const struct allocator_array array = {.doubles = &field, .count = 1};
  enum allocator_status null_status = allocator_create_arrays(NULL, 1);
  enum allocator_status empty_status = allocator_create_arrays(&array, 0);
  allocator_free_arrays(&array, 0);
  size_t failure_count = unit_test_report("allocator_create_arrays() refuses", "no list", null_status == ALLOCATOR_BAD_ARGUMENT);
  failure_count += unit_test_report("allocator_create_arrays() refuses", "a list without an entry, and the field stays", empty_status == ALLOCATOR_BAD_ARGUMENT && field == &value);
  return failure_count;
}

/**
 * Free arrays that the program made by hand, with a list that names each field twice. Only the
 * strict allocator says that a block is freed a second time.
 *
 * @return size_t
 *   The number of tests that failed.
 */
static size_t test_fields_listed_twice(void) {
  struct allocator_strict strict;
  const struct allocator *plain = plain_allocator();
  bool is_started = (allocator_strict_start(&strict, 1000, plain) == ALLOCATOR_OK);
  struct allocator functions = allocator_strict_functions(&strict);
  choose_allocator(&functions);
  struct test_network network = {.weights = allocator_allocate_double(WEIGHT_COUNT), .order = allocator_allocate_size_t(ORDER_COUNT)};
  bool is_filled = network.weights != NULL && network.order != NULL;
  const struct allocator_array arrays[] = {
    {.doubles = &network.weights, .count = WEIGHT_COUNT},
    {.sizes = &network.order, .count = ORDER_COUNT},
    {.doubles = &network.weights, .count = WEIGHT_COUNT},
    {.sizes = &network.order, .count = ORDER_COUNT},
  };
  allocator_free_arrays(arrays, sizeof(arrays) / sizeof(arrays[0]));
  size_t mistake_count = allocator_strict_finish(&strict);
  choose_allocator(NULL);
  bool is_empty = is_empty_network(&network);
  size_t failure_count = unit_test_report("the strict allocator behind the arrays", "it starts, and gives two blocks", is_started && is_filled);
  return failure_count + unit_test_report("allocator_free_arrays()", "a field that stands in two entries is freed once", mistake_count == 0 && is_empty);
}

/** {@inheritdoc} */
size_t run_arrays_unit_tests(void) {
  struct allocator_counter counter;
  struct allocator functions;
  bool is_started = start_plain_counter(&counter, &functions);
  choose_allocator(&functions);
  size_t failure_count = unit_test_report("the counter behind the arrays", "it starts", is_started);
  failure_count += test_arrays(&counter);
  failure_count += test_no_memory(&counter);
  failure_count += test_wrong_lists(&counter);
  failure_count += test_impossible_lists();
  failure_count += test_empty_lists();
  size_t block_count = allocator_counter_blocks(&counter);
  failure_count += unit_test_report("the arrays of an object", "nothing is left", block_count == 0);
  choose_allocator(NULL);
  failure_count += test_fields_listed_twice();
  return failure_count;
}
