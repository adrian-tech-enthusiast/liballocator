#include <stdlib.h>
#include "allocator_unit_tests.h"
#include "random_unit_tests.h"
#include "set_unit_tests.h"

/**
 * Run every unit test.
 *
 * @return int
 *   EXIT_SUCCESS when all of them pass; otherwise EXIT_FAILURE.
 */
int main(void) {
  // First of all: it sets the allocator that the others use.
  int set_status = run_set_unit_tests();
  int allocator_status = run_allocator_unit_tests();
  int random_status = run_random_unit_tests();
  if (set_status == EXIT_FAILURE || allocator_status == EXIT_FAILURE || random_status == EXIT_FAILURE) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
