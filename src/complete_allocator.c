/**
 * @file complete_allocator.c
 * @brief The choice of a source: the one that the caller names, or the default.
 */

#include "complete_allocator.h"
#include "default_allocator.h"

/** {@inheritdoc} */
int allocator_is_complete(const struct allocator *allocator) {
  if (allocator == NULL) {
    return 0;
  }
  return allocator->allocate != NULL && allocator->resize != NULL && allocator->release != NULL;
}

/** {@inheritdoc} */
struct allocator allocator_without_functions(void) {
  struct allocator functions = {NULL, NULL, NULL, NULL};
  return functions;
}

/** {@inheritdoc} */
const struct allocator *allocator_source_or_default(const struct allocator *source) {
  const struct allocator *chosen_source = source;
  if (source == NULL) {
    chosen_source = allocator_default();
  }
  if (!allocator_is_complete(chosen_source)) {
    return NULL;
  }
  return chosen_source;
}
