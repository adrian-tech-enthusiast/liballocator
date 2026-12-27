/**
 * @file write_past_end.c
 * @brief A planted mistake: a number is written behind the end of a block.
 */

#include <stdlib.h>
#include <allocator.h>

/**
 * Write one number behind the end of a block.
 *
 * @return int
 *   EXIT_SUCCESS, or EXIT_FAILURE without a block.
 */
int main(void) {
  int *numbers = allocator_allocate(4, sizeof(int));
  if (numbers == NULL) {
    return EXIT_FAILURE;
  }
  numbers[4] = 1;
  allocator_free(numbers);
  return EXIT_SUCCESS;
}
