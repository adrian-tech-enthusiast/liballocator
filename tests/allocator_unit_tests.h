/**
 * @file allocator_unit_tests.h
 * @brief The tests of the three functions that give, resize and free blocks.
 */

#ifndef ALLOCATOR_UNIT_TESTS_H
#define ALLOCATOR_UNIT_TESTS_H

/**
 * Test the four functions of allocator.h for blocks, one call at a time.
 *
 * @param const char *allocator_name
 *   Where the blocks come from, for the lines of the checks.
 *
 * @return int
 *   EXIT_SUCCESS when every test passes; otherwise EXIT_FAILURE.
 */
int run_allocator_unit_tests(const char *allocator_name);

#endif // ALLOCATOR_UNIT_TESTS_H
