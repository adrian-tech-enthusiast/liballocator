#include <stdio.h>
#include <stdlib.h>
#include "random_calls.h"
#include "random_unit_tests.h"
#include "report.h"
#include "thread_calls.h"

/**
 * The runs on one thread, each with a seed of its own, from 1 on.
 */
#define SEED_COUNT 3

/** {@inheritdoc} */
int run_random_unit_tests(void) {
  int failure_count = 0;
  for (uint64_t seed = 1; seed <= SEED_COUNT; seed++) {
    char name[80];
    size_t wrong_count = run_random_calls(seed, 5000, 3000);
    snprintf(name, sizeof(name), "5000 random steps with seed %d lose no byte", (int)seed);
    failure_count += report_check("all three functions", wrong_count == 0, name);
  }
  size_t thread_wrong_count = run_thread_calls();
  failure_count += report_check("all three functions", thread_wrong_count == 0, "eight threads at once lose no byte");
  if (failure_count > 0) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
