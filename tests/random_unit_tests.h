#ifndef RANDOM_UNIT_TESTS_H
#define RANDOM_UNIT_TESTS_H

/**
 * Allocate, resize and free by chance, and check every byte of every block.
 *
 * @return int
 *   EXIT_SUCCESS when every test passes; otherwise EXIT_FAILURE.
 */
int run_random_unit_tests(void);

#endif // RANDOM_UNIT_TESTS_H
