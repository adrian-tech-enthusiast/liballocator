/**
 * @file use_after_free.c
 * @brief A planted mistake: a block is read after it was freed.
 */

#include <stdlib.h>
#include <allocator.h>

/**
 * Read a block that was freed.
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
  return (numbers[0] == 1) ? EXIT_SUCCESS : EXIT_FAILURE;
}
