/**
 * @file no_null_check.c
 * @brief A planted mistake: nobody looks whether there is a block.
 */

#include <stdlib.h>
#include <allocator.h>

/**
 * Use a block without a look whether there is one.
 *
 * @return int
 *   EXIT_SUCCESS, or EXIT_FAILURE without a block.
 */
int main(void) {
  int *numbers = allocator_allocate(4, sizeof(int));
  numbers[0] = 1;
  int result = numbers[0];
  allocator_free(numbers);
  return (result == 1) ? EXIT_SUCCESS : EXIT_FAILURE;
}
