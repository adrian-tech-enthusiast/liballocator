/**
 * @file marked_block.c
 * @brief Look at the bytes of a marked block, and fill it anew.
 */

#include <string.h>
#include "marked_block.h"

/** {@inheritdoc} */
size_t count_wrong_bytes(const struct marked_block *block) {
  size_t wrong_count = 0;
  for (size_t i = 0; i < block->size; i++) {
    wrong_count += (block->bytes[i] == block->mark) ? 0 : 1;
  }
  return wrong_count;
}

/** {@inheritdoc} */
size_t renew_marked_block(struct marked_block *block, unsigned char *bytes, size_t size, unsigned char mark) {
  struct marked_block kept_part = {bytes, block->size, block->mark};
  if (size < block->size) {
    kept_part.size = size;
  }
  size_t wrong_count = count_wrong_bytes(&kept_part);
  block->bytes = bytes;
  block->size = size;
  block->mark = mark;
  memset(bytes, mark, size);
  return wrong_count;
}
