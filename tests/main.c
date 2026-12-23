#include <stdlib.h>
#include "allocator_unit_tests.h"
#include "random_unit_tests.h"

/**
 * Run every unit test.
 *
 * @return int
 *   EXIT_SUCCESS when all of them pass; otherwise EXIT_FAILURE.
 */
int main(void) {
  int allocator_status = run_allocator_unit_tests();
  int random_status = run_random_unit_tests();
  if (allocator_status == EXIT_FAILURE || random_status == EXIT_FAILURE) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
