/**
 * @file use_after_resize.c
 * @brief A planted mistake: a block is read at its old address.
 */

#include <stdlib.h>
#include <allocator.h>

/**
 * Read a block at its old address, after it got a new size.
 *
 * @return int
 *   EXIT_SUCCESS, or EXIT_FAILURE without a block.
 */
int main(void) {
  int *numbers = allocator_allocate(4, sizeof(int));
  if (numbers == NULL) {
    return EXIT_FAILURE;
  }
  numbers[0] = 1;
  int *more_numbers = allocator_resize(numbers, 400, sizeof(int));
  if (more_numbers == NULL) {
    allocator_free(numbers);
    return EXIT_FAILURE;
  }
  int result = numbers[0];
  allocator_free(more_numbers);
  return (result == 1) ? EXIT_SUCCESS : EXIT_FAILURE;
}
