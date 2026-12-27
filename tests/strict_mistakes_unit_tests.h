/**
 * @file strict_mistakes_unit_tests.h
 * @brief The tests of every mistake that the strict allocator finds.
 */

#ifndef STRICT_MISTAKES_UNIT_TESTS_H
#define STRICT_MISTAKES_UNIT_TESTS_H

/**
 * Make every mistake that the strict allocator knows, first with a kind one.
 *
 * @return int
 *   EXIT_SUCCESS when every test passes; otherwise EXIT_FAILURE.
 */
int run_strict_mistakes_unit_tests(void);

#endif // STRICT_MISTAKES_UNIT_TESTS_H
