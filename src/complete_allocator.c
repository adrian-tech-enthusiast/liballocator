#include "complete_allocator.h"

/** {@inheritdoc} */
int allocator_is_complete(const struct allocator *allocator) {
  if (allocator == NULL) {
    return 0;
  }
  return allocator->allocate != NULL && allocator->resize != NULL && allocator->release != NULL;
}
