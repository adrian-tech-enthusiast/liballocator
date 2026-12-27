/**
 * @file set_unit_tests.h
 * @brief The tests of allocator_set(), and of what an allocator is asked for.
 */

#ifndef SET_UNIT_TESTS_H
#define SET_UNIT_TESTS_H

/**
 * Test allocator_set(), and set the allocator that all other tests use. So it
 * has to run before them.
 *
 * @return int
 *   EXIT_SUCCESS when every test passes; otherwise EXIT_FAILURE.
 */
int run_set_unit_tests(void);

#endif // SET_UNIT_TESTS_H
