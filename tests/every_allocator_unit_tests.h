#ifndef EVERY_ALLOCATOR_UNIT_TESTS_H
#define EVERY_ALLOCATOR_UNIT_TESTS_H

/**
 * Run the tests of the three functions, and random calls, on each allocator:
 * malloc(), the counter, the arena, and a counter on an arena.
 *
 * @return int
 *   EXIT_SUCCESS when every test passes; otherwise EXIT_FAILURE.
 */
int run_every_allocator_unit_tests(void);

#endif // EVERY_ALLOCATOR_UNIT_TESTS_H
