/**
 * @file allocator_strict_kept_blocks.c
 * @brief The freed blocks that the strict allocator keeps back, so that a later write into one of
 *   them is noticed. The oldest one goes to the source first.
 */

#include "../include/allocator_strict.h"
#include "allocator_strict_kept_blocks.h"
#include "allocator_strict_marks.h"
#include "block_table.h"

/**
 * Take the block out that is kept back for the longest time. The caller has the lock,
 * and there is one.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 *
 * @return struct allocator_block_record
 *   The block.
 */
static struct allocator_block_record allocator_strict_take_oldest(struct allocator_strict *strict) {
  const struct allocator_block_record *found = allocator_internal_block_table_find(&strict->table, strict->first_freed);
  struct allocator_block_record oldest = allocator_internal_block_table_take(&strict->table, found);
  strict->kept_bytes -= allocator_internal_strict_whole_size(oldest.size);
  strict->first_freed = oldest.next_freed;

  // No block is kept back any more. The source can give the address of the last one again, and
  // then last_freed would stand for a block that is in use.
  if (strict->first_freed == NULL) {
    strict->last_freed = NULL;
  }
  return oldest;
}

/**
 * Take a block out of those that are kept back, when they have too many bytes.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param size_t most_bytes
 *   How many bytes may be kept back.
 *
 * @return struct allocator_block_record
 *   The oldest one. Its block is NULL when there aren't too many bytes.
 */
static struct allocator_block_record allocator_strict_take_above(struct allocator_strict *strict, size_t most_bytes) {
  struct allocator_block_record record = {.block = NULL};
  allocator_internal_block_table_lock(&strict->table);
  if (strict->kept_bytes > most_bytes) {
    record = allocator_strict_take_oldest(strict);
  }
  allocator_internal_block_table_unlock(&strict->table);
  return record;
}

/**
 * Look at a freed block for the last time, and give it to the source.
 *
 * @param struct allocator_strict *strict
 *   The strict allocator.
 * @param const struct allocator_block_record *record
 *   The block, which is no longer in the table.
 */
static void allocator_strict_give_back(struct allocator_strict *strict, const struct allocator_block_record *record) {
  allocator_internal_strict_check_block(strict, record);
  void *whole_block = (unsigned char *)record->block - GUARD_SIZE;
  strict->source.release(whole_block, strict->source.context);
  allocator_internal_block_table_give_back(&strict->table, &strict->source);
}

/** {@inheritdoc} */
void allocator_internal_strict_give_back_above(struct allocator_strict *strict, size_t most_bytes) {
  struct allocator_block_record record = allocator_strict_take_above(strict, most_bytes);
  while (record.block != NULL) {
    allocator_strict_give_back(strict, &record);
    record = allocator_strict_take_above(strict, most_bytes);
  }
}

/** {@inheritdoc} */
void allocator_internal_strict_keep_back(struct allocator_strict *strict, const struct allocator_block_record *record) {
  allocator_internal_block_table_lock(&strict->table);
  if (strict->last_freed == NULL) {
    strict->first_freed = record->block;
  } else {
    struct allocator_block_record *last_record = allocator_internal_block_table_find(&strict->table, strict->last_freed);
    last_record->next_freed = record->block;
  }
  strict->last_freed = record->block;
  strict->kept_bytes += allocator_internal_strict_whole_size(record->size);
  allocator_internal_block_table_unlock(&strict->table);
}
