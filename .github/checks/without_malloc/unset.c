#include <stdio.h>
#include <stdlib.h>
#include <allocator.h>
#include <allocator_counter.h>

/**
 * Ask for a block without an allocator, and start a counter without a source, in
 * a library that was built without malloc().
 *
 * @return int
 *   EXIT_SUCCESS when both are refused; otherwise EXIT_FAILURE.
 */
int main(void) {
  void *block = allocator_allocate(1, 1);
  if (block != NULL) {
    printf("[Failed] allocator_allocate(): there is a block, and nobody set an allocator.\n");
    return EXIT_FAILURE;
  }
  printf("[Passed] allocator_allocate(): no block without an allocator.\n");
  struct allocator_counter counter;
  int start_status = allocator_counter_start(&counter, NULL);
  if (start_status != 1) {
    printf("[Failed] allocator_counter_start(): a counter started without a source.\n");
    return EXIT_FAILURE;
  }
  printf("[Passed] allocator_counter_start(): no counter without a source.\n");
  int install_status = allocator_counter_install(&counter);
  if (install_status != 1) {
    printf("[Failed] allocator_counter_install(): a counter is in place without a source.\n");
    return EXIT_FAILURE;
  }
  printf("[Passed] allocator_counter_install(): no counter without a source.\n");
  return EXIT_SUCCESS;
}
