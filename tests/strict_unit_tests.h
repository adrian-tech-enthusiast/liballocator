/**
 * @file strict_unit_tests.h
 * @brief The tests of the strict allocator on right programs, at its limits and without
 *   memory.
 */

#ifndef STRICT_UNIT_TESTS_H
#define STRICT_UNIT_TESTS_H

/**
 * Test the strict allocator on right programs, at its limits and without memory.
 *
 * @return int
 *   EXIT_SUCCESS when every test passes; otherwise EXIT_FAILURE.
 */
int run_strict_unit_tests(void);

#endif // STRICT_UNIT_TESTS_H
