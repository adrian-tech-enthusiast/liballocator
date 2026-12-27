/**
 * @file read_past_end.c
 * @brief A planted mistake: a number behind the end of a block is read.
 */

#include <stdlib.h>
#include <allocator.h>

/**
 * Read one number behind the end of a block.
 *
 * @return int
 *   EXIT_SUCCESS, or EXIT_FAILURE without a block.
 */
int main(void) {
  int *numbers = allocator_allocate(4, sizeof(int));
  if (numbers == NULL) {
    return EXIT_FAILURE;
  }
  numbers[3] = 1;
  int result = numbers[4];
  allocator_free(numbers);
  return (result == 1) ? EXIT_SUCCESS : EXIT_FAILURE;
}
