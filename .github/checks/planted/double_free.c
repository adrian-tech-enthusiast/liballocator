/**
 * @file double_free.c
 * @brief A planted mistake: a block is freed twice.
 */

#include <stdlib.h>
#include <allocator.h>

/**
 * Free a block twice.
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
  allocator_free(numbers);
  allocator_free(numbers);
  return EXIT_SUCCESS;
}
