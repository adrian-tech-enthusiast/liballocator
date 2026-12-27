/**
 * @file stress_unit_tests.h
 * @brief The tests of the stress allocator.
 */

#ifndef STRESS_UNIT_TESTS_H
#define STRESS_UNIT_TESTS_H

/**
 * Test the rounds of the stress allocator, and what it reports.
 *
 * @return int
 *   EXIT_SUCCESS when every test passes; otherwise EXIT_FAILURE.
 */
int run_stress_unit_tests(void);

#endif // STRESS_UNIT_TESTS_H
