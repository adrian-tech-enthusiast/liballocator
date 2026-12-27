/**
 * @file read_before_set.c
 * @brief A planted mistake: a number is read before anybody set it.
 */

#include <stdlib.h>
#include <allocator.h>

/**
 * Read a number that nobody set.
 *
 * @return int
 *   EXIT_SUCCESS, or EXIT_FAILURE without a block or for one number.
 */
int main(void) {
  int *numbers = allocator_allocate(4, sizeof(int));
  if (numbers == NULL) {
    return EXIT_FAILURE;
  }
  numbers[0] = 1;
  int result = numbers[2];
  allocator_free(numbers);
  if (result == 1234567) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
