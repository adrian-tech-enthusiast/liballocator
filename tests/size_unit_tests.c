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
 * @file size_unit_tests.c
 * @brief The tests of sizes that are multiplied and added.
 */

#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <test.h>
#include "../include/allocator_size.h"
#include "size_unit_tests.h"

/**
 * The bits of a size_t, and of one half of it.
 */
#define SIZE_BITS (sizeof(size_t) * CHAR_BIT)
#define HALF_BITS (SIZE_BITS / 2)

/**
 * The numbers around each power of 2: one less, the power, and one more.
 */
#define NUMBERS_PER_POWER 3
#define NUMBER_COUNT (SIZE_BITS * NUMBERS_PER_POWER)

/**
 * Two numbers, with their product and their sum.
 */
struct number_case {

  /**
   * What is special about them.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The first number.
   *
   * @var size_t first.
   */
  size_t first;

  /**
   * The second number.
   *
   * @var size_t second.
   */
  size_t second;

  /**
   * What allocator_size_multiply() has to give.
   *
   * @var size_t product.
   */
  size_t product;

  /**
   * What allocator_size_add() has to give.
   *
   * @var size_t sum.
   */
  size_t sum;
};

/**
 * The numbers at the edges. SIZE_MAX is a multiple of 3 for every size_t with an
 * even number of bits, so the products with 3 come to it exactly.
 */
static const struct number_case number_cases[] = {
  {"0 and 0", 0, 0, 0, 0},
  {"0 and 1", 0, 1, 0, 1},
  {"1 and 1", 1, 1, 1, 2},
  {"6 and 7", 6, 7, 42, 13},
  {"0 and SIZE_MAX", 0, SIZE_MAX, 0, SIZE_MAX},
  {"1 and SIZE_MAX", 1, SIZE_MAX, SIZE_MAX, SIZE_MAX},
  {"2 and SIZE_MAX", 2, SIZE_MAX, SIZE_MAX, SIZE_MAX},
  {"SIZE_MAX twice", SIZE_MAX, SIZE_MAX, SIZE_MAX, SIZE_MAX},
  {"1 and the number below SIZE_MAX", 1, SIZE_MAX - 1, SIZE_MAX - 1, SIZE_MAX},
  {"1 and two below SIZE_MAX", 1, SIZE_MAX - 2, SIZE_MAX - 2, SIZE_MAX - 1},
  {"2 and the largest number whose double fits", 2, SIZE_MAX / 2, SIZE_MAX - 1, SIZE_MAX / 2 + 2},
  {"2 and one more", 2, SIZE_MAX / 2 + 1, SIZE_MAX, SIZE_MAX / 2 + 3},
  {"3 and the largest number that fits three times", 3, SIZE_MAX / 3 - 1, SIZE_MAX - 3, SIZE_MAX / 3 + 2},
  {"3 and one more, which is exactly SIZE_MAX", 3, SIZE_MAX / 3, SIZE_MAX, SIZE_MAX / 3 + 3},
  {"3 and two more", 3, SIZE_MAX / 3 + 1, SIZE_MAX, SIZE_MAX / 3 + 4},
  {"one half of SIZE_MAX and the other one", SIZE_MAX / 2, SIZE_MAX / 2 + 1, SIZE_MAX, SIZE_MAX},
};

/**
 * Compare the results at the edges, each pair in both orders.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_edges(void) {
  int failure_count = 0;
  size_t case_count = sizeof(number_cases) / sizeof(number_cases[0]);
  for (size_t i = 0; i < case_count; i++) {
    const struct number_case *test = &number_cases[i];
    size_t product = allocator_size_multiply(test->first, test->second);
    size_t other_product = allocator_size_multiply(test->second, test->first);
    size_t sum = allocator_size_add(test->first, test->second);
    size_t other_sum = allocator_size_add(test->second, test->first);
    failure_count += unit_test_report("allocator_size_multiply()", product == test->product && other_product == test->product, test->name);
    failure_count += unit_test_report("allocator_size_add()", sum == test->sum && other_sum == test->sum, test->name);
  }
  return failure_count;
}

/**
 * Multiply as on paper, with the two halves of each number as its digits.
 *
 * @param size_t first
 *   The first number.
 * @param size_t second
 *   The second number.
 *
 * @return size_t
 *   The product, or SIZE_MAX when it doesn't fit.
 */
static size_t multiply_by_halves(size_t first, size_t second) {
  size_t low_mask = ((size_t)1 << HALF_BITS) - 1;
  size_t first_high = first >> HALF_BITS;
  size_t first_low = first & low_mask;
  size_t second_high = second >> HALF_BITS;
  size_t second_low = second & low_mask;

  // Two high digits have their place above a size_t.
  if (first_high != 0 && second_high != 0) {
    return SIZE_MAX;
  }

  // One of the two products is 0. What goes over the low half is carried.
  size_t low = first_low * second_low;
  size_t middle = first_high * second_low + first_low * second_high;
  if (middle > low_mask) {
    return SIZE_MAX;
  }
  size_t high = middle + (low >> HALF_BITS);
  if (high > low_mask) {
    return SIZE_MAX;
  }
  return (high << HALF_BITS) | (low & low_mask);
}

/**
 * Add as on paper, with the two halves of each number as its digits.
 *
 * @param size_t first
 *   The first number.
 * @param size_t second
 *   The second number.
 *
 * @return size_t
 *   The sum, or SIZE_MAX when it doesn't fit.
 */
static size_t add_by_halves(size_t first, size_t second) {
  size_t low_mask = ((size_t)1 << HALF_BITS) - 1;
  size_t low = (first & low_mask) + (second & low_mask);
  size_t high = (first >> HALF_BITS) + (second >> HALF_BITS) + (low >> HALF_BITS);
  if (high > low_mask) {
    return SIZE_MAX;
  }
  return (high << HALF_BITS) | (low & low_mask);
}

/**
 * Write the numbers around each power of 2.
 *
 * @param size_t numbers_out[NUMBER_COUNT]
 *   Receives them.
 */
static void write_numbers_near_powers(size_t numbers_out[NUMBER_COUNT]) {
  for (size_t bit = 0; bit < SIZE_BITS; bit++) {
    size_t power = (size_t)1 << bit;
    numbers_out[bit * NUMBERS_PER_POWER] = power - 1;
    numbers_out[bit * NUMBERS_PER_POWER + 1] = power;
    numbers_out[bit * NUMBERS_PER_POWER + 2] = power + 1;
  }
}

/**
 * Compare all pairs of numbers around the powers of 2 with the results that come
 * from their halves.
 *
 * @return int
 *   The number of tests that failed.
 */
static int test_powers(void) {
  size_t numbers[NUMBER_COUNT];
  write_numbers_near_powers(numbers);
  size_t wrong_products = 0;
  size_t wrong_sums = 0;
  for (size_t i = 0; i < NUMBER_COUNT * NUMBER_COUNT; i++) {
    size_t first = numbers[i / NUMBER_COUNT];
    size_t second = numbers[i % NUMBER_COUNT];
    size_t product = allocator_size_multiply(first, second);
    size_t expected_product = multiply_by_halves(first, second);
    size_t sum = allocator_size_add(first, second);
    size_t expected_sum = add_by_halves(first, second);
    wrong_products += (product == expected_product) ? 0 : 1;
    wrong_sums += (sum == expected_sum) ? 0 : 1;
  }
  int failure_count = unit_test_report("allocator_size_multiply()", wrong_products == 0, "all pairs around the powers of 2");
  failure_count += unit_test_report("allocator_size_add()", wrong_sums == 0, "all pairs around the powers of 2");
  return failure_count;
}

/** {@inheritdoc} */
int run_size_unit_tests(void) {
  int failure_count = test_edges();
  failure_count += test_powers();
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
