#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "../include/allocator_analyzer.h"

/**
 * Ask for an array that is larger than any memory.
 *
 * @return int
 *   EXIT_SUCCESS when it is refused; otherwise EXIT_FAILURE.
 */
static int test_huge_list(void) {
  size_t capacity = 0;
#ifndef __SANITIZE_ADDRESS__  // It ends a program that asks for so much.
  void *list = allocator_make_room(NULL, 0, &capacity, SIZE_MAX / 32);
  if (list != NULL) {
    printf("There is an array at %p.\n", list);  // Without a use, gcc leaves the request out.
    allocator_free(list);
    return EXIT_FAILURE;
  }
#endif
  printf("%zu\n", capacity);
  return EXIT_SUCCESS;
}

/**
 * Let an array grow.
 *
 * @return int
 *   EXIT_SUCCESS when it had room for its items; otherwise EXIT_FAILURE.
 */
static int test_list(void) {
  size_t capacity = 0;
  int *list = allocator_make_room(NULL, 0, &capacity, sizeof(int));
  if (list == NULL) {
    return EXIT_FAILURE;
  }
  list[0] = 4;
  int *same_list = allocator_make_room(list, 1, &capacity, sizeof(int));
  int *longer_list = allocator_make_room(same_list, 16, &capacity, sizeof(int));
  if (longer_list == NULL) {
    allocator_free(same_list);
    return EXIT_FAILURE;
  }
  printf("%d %zu\n", longer_list[0], capacity);
  allocator_free(longer_list);
  return EXIT_SUCCESS;
}

/**
 * Run the functions that gcc's analyzer reads, once each: what they show it has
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
  int list_status = test_list();
  if (list_status != EXIT_SUCCESS) {
    return EXIT_FAILURE;
  }
  int huge_status = test_huge_list();
  return huge_status;
}
