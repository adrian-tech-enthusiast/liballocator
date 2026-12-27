/**
 * @file measure_unit_tests.h
 * @brief The tests of a counter that measures bytes.
 */

#ifndef MEASURE_UNIT_TESTS_H
#define MEASURE_UNIT_TESTS_H

/**
 * Test the bytes that a counter measures, their peak, and its two limits, also with
 * other threads.
 *
 * @return int
 *   EXIT_SUCCESS when every test passes; otherwise EXIT_FAILURE.
 */
int run_measure_unit_tests(void);

#endif // MEASURE_UNIT_TESTS_H
