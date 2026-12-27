#ifndef NULL_UNIT_TESTS_H
#define NULL_UNIT_TESTS_H

/**
 * @file null_unit_tests.h
 * @brief The tests for NULL in place of an allocator, the same for all of them.
 */

/**
 * Call every function that takes an allocator of this library with NULL.
 *
 * @return int
 *   EXIT_SUCCESS when all tests pass; otherwise EXIT_FAILURE.
 */
int run_null_unit_tests(void);

#endif // NULL_UNIT_TESTS_H
