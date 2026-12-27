#include <stdlib.h>
#include "arena_unit_tests.h"
#include "block_table_unit_tests.h"
#include "counter_unit_tests.h"
#include "every_allocator_unit_tests.h"
#include "make_room_unit_tests.h"
#include "measure_unit_tests.h"
#include "null_unit_tests.h"
#include "number_list_unit_tests.h"
#include "pool_unit_tests.h"
#include "set_unit_tests.h"
#include "size_unit_tests.h"
#include "strict_mistakes_unit_tests.h"
#include "strict_unit_tests.h"
#include "stress_unit_tests.h"
#include "thread_unit_tests.h"

/**
 * Run every unit test.
 *
 * @return int
 *   EXIT_SUCCESS when all of them pass; otherwise EXIT_FAILURE.
 */
int main(void) {
  // First of all: it sets the allocator that the others use.
  int statuses[15];
  statuses[0] = run_set_unit_tests();
  statuses[1] = run_every_allocator_unit_tests();
  statuses[2] = run_counter_unit_tests();
  statuses[3] = run_arena_unit_tests();
  statuses[4] = run_thread_unit_tests();
  statuses[5] = run_size_unit_tests();
  statuses[6] = run_block_table_unit_tests();
  statuses[7] = run_strict_mistakes_unit_tests();
  statuses[8] = run_strict_unit_tests();
  statuses[9] = run_measure_unit_tests();
  statuses[10] = run_stress_unit_tests();
  statuses[11] = run_number_list_unit_tests();
  statuses[12] = run_pool_unit_tests();
  statuses[13] = run_make_room_unit_tests();
  statuses[14] = run_null_unit_tests();
  for (int i = 0; i < 15; i++) {
    if (statuses[i] == EXIT_FAILURE) {
      return EXIT_FAILURE;
    }
  }
  return EXIT_SUCCESS;
}
