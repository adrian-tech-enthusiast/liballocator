/**
 * @file every_allocator_unit_tests.h
 * @brief The same tests on every allocator of the library.
 */

#ifndef EVERY_ALLOCATOR_UNIT_TESTS_H
#define EVERY_ALLOCATOR_UNIT_TESTS_H

/**
 * Run the tests of the four functions, and random calls, on each allocator: malloc(), the
 * counter, the strict and the stress allocator, the arena, a counter and a strict allocator
 * on an arena, and three pools.
 *
 * @return int
 *   EXIT_SUCCESS when every test passes; otherwise EXIT_FAILURE.
 */
int run_every_allocator_unit_tests(void);

#endif // EVERY_ALLOCATOR_UNIT_TESTS_H
