#ifndef MAKE_ROOM_UNIT_TESTS_H
#define MAKE_ROOM_UNIT_TESTS_H

/**
 * @file make_room_unit_tests.h
 * @brief The tests for allocator_make_room().
 */

/**
 * Let arrays grow, and hand in arrays that can't.
 *
 * @return int
 *   EXIT_SUCCESS when all tests pass; otherwise EXIT_FAILURE.
 */
int run_make_room_unit_tests(void);

#endif // MAKE_ROOM_UNIT_TESTS_H
