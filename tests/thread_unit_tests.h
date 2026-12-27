/**
 * @file thread_unit_tests.h
 * @brief The tests with several threads at once.
 */

#ifndef THREAD_UNIT_TESTS_H
#define THREAD_UNIT_TESTS_H

/**
 * Make random calls on eight threads at once: on malloc(), on the counter, and
 * on an arena with a lock around it.
 *
 * @return int
 *   EXIT_SUCCESS when every test passes; otherwise EXIT_FAILURE.
 */
int run_thread_unit_tests(void);

#endif // THREAD_UNIT_TESTS_H
