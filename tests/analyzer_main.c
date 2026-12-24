#include <stdio.h>
#include <stdlib.h>
#include "../include/allocator_analyzer.h"

/**
 * Run the four functions that gcc's analyzer reads, once each: what they show it has
 * to be right too.
 *
 * @return int
 *   EXIT_SUCCESS when they gave their blocks; otherwise EXIT_FAILURE.
 */
int main(void) {
  int *numbers = allocator_allocate(2, sizeof(int));
  if (numbers == NULL) {
    return EXIT_FAILURE;
  }
  numbers[0] = 1;
  numbers[1] = 2;
  int *more_numbers = allocator_resize(numbers, 3, sizeof(int));
  if (more_numbers == NULL) {
    allocator_free(numbers);
    return EXIT_FAILURE;
  }
  more_numbers[2] = 3;
  printf("%d %d %d\n", more_numbers[0], more_numbers[1], more_numbers[2]);
  allocator_free(more_numbers);
  int *sums = allocator_allocate_zeroed(2, sizeof(int));
  if (sums == NULL) {
    return EXIT_FAILURE;
  }
  printf("%d %d\n", sums[0], sums[1]);
  allocator_free(sums);
  return EXIT_SUCCESS;
}
