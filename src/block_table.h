/*
  +----------------------------------------------------------------------+
  | Copyright 2026 Adrián Morelos                                        |
  +----------------------------------------------------------------------+
  | This source file is subject to the Apache License 2.0 that is        |
  | bundled with this package in the file LICENSE, and is available      |
  | through the World Wide Web at                                        |
  | <https://www.apache.org/licenses/LICENSE-2.0>.                       |
  |                                                                      |
  | SPDX-License-Identifier: Apache-2.0                                  |
  +----------------------------------------------------------------------+
  | Author: Adrián Morelos <https://github.com/adrian-tech-enthusiast>   |
  +----------------------------------------------------------------------+
*/

/**
 * @file block_table.h
 * @brief The functions of the table that knows every block of an allocator, for the library only.
 */

#ifndef BLOCK_TABLE_H
#define BLOCK_TABLE_H

#include <stdbool.h>
#include "../include/allocator_block_table.h"
#include "../include/allocator_status_codes.h"
#include "../include/allocator_type.h"

/**
 * What is known of one block.
 */
struct allocator_block_record {

  /**
   * The address that the program has. NULL in an empty place of the table.
   *
   * @var void *block.
   */
  void *block;

  /**
   * The size in bytes that the program asked for.
   *
   * @var size_t size.
   */
  size_t size;

  /**
   * The request that gave the block, counted from 1.
   *
   * @var size_t request_number.
   */
  size_t request_number;

  /**
   * True when the program freed the block, and it is kept back.
   *
   * @var bool is_freed.
   */
  bool is_freed;

  /**
   * True when the program was told that it never freed the block.
   *
   * @var bool is_told.
   */
  bool is_told;

  /**
   * The block that was freed after this one, or NULL.
   *
   * @var void *next_freed.
   */
  void *next_freed;
};

/**
 * Start a table without a block.
 *
 * @param struct allocator_block_table *table
 *   The table.
 */
void allocator_internal_block_table_start(struct allocator_block_table *table);

/**
 * Wait until no other thread has the lock, and take it. It is never held while an
 * allocator or the program is called. Most of the time it is held for a few steps
 * only; when the table grows, all records move while it is held.
 *
 * @param struct allocator_block_table *table
 *   The table.
 */
void allocator_internal_block_table_lock(struct allocator_block_table *table);

/**
 * Give the lock back.
 *
 * @param struct allocator_block_table *table
 *   The table.
 */
void allocator_internal_block_table_unlock(struct allocator_block_table *table);

/**
 * Reserve a place for one more block, and make the table larger when it has to
 * be. The caller doesn't have the lock.
 *
 * A place stays reserved until allocator_internal_block_table_give_back(), also while its
 * record is taken out. So a record can always be put back.
 *
 * @param struct allocator_block_table *table
 *   The table.
 * @param const struct allocator *source
 *   Where the memory of the table comes from.
 *
 * @return enum allocator_status
 *   ALLOCATOR_OK when the place is reserved; ALLOCATOR_NO_MEMORY when there is none for a
 *   larger table.
 */
enum allocator_status allocator_internal_block_table_reserve(struct allocator_block_table *table, const struct allocator *source);

/**
 * Give up a reserved place that holds no record. With the last one, the memory
 * of the table goes back. The caller doesn't have the lock.
 *
 * @param struct allocator_block_table *table
 *   The table.
 * @param const struct allocator *source
 *   Where the memory of the table came from.
 */
void allocator_internal_block_table_give_back(struct allocator_block_table *table, const struct allocator *source);

/**
 * Reserve a place, and get a block for it. The caller doesn't have the lock.
 *
 * @param struct allocator_block_table *table
 *   The table. Without a block, its place isn't reserved any more.
 * @param const struct allocator *source
 *   Where the memory of the table comes from.
 * @param const struct allocator *owner
 *   Where the block comes from.
 * @param size_t size
 *   The size of the block in bytes.
 *
 * @return void*
 *   The block, which has no record yet; NULL when there is no memory.
 */
void* allocator_internal_block_table_get_block(struct allocator_block_table *table, const struct allocator *source, const struct allocator *owner, size_t size);

/**
 * Put a record into a reserved place. The caller has the lock.
 *
 * @param struct allocator_block_table *table
 *   The table, which has no record of this block.
 * @param const struct allocator_block_record *record
 *   The record, which is copied.
 */
void allocator_internal_block_table_put(struct allocator_block_table *table, const struct allocator_block_record *record);

/**
 * Find the record of a block. The caller has the lock. The address is compared
 * only, so it may be any.
 *
 * @param const struct allocator_block_table *table
 *   The table.
 * @param const void *block
 *   The address, not NULL.
 *
 * @return struct allocator_block_record*
 *   The record in the table, valid until the lock is given back; NULL when there
 *   is none.
 */
struct allocator_block_record* allocator_internal_block_table_find(const struct allocator_block_table *table, const void *block);

/**
 * Take a record out. Its place stays reserved. The caller has the lock.
 *
 * @param struct allocator_block_table *table
 *   The table.
 * @param const struct allocator_block_record *found
 *   The record in the table, as allocator_internal_block_table_find() gave it. Afterwards
 *   another record can stand there.
 *
 * @return struct allocator_block_record
 *   A copy of the record.
 */
struct allocator_block_record allocator_internal_block_table_take(struct allocator_block_table *table, const struct allocator_block_record *found);

/**
 * Look a block up, and take its record out. Its place stays reserved. The caller
 * doesn't have the lock.
 *
 * @param struct allocator_block_table *table
 *   The table.
 * @param const void *block
 *   The address, not NULL.
 *
 * @return struct allocator_block_record
 *   The record; its block is NULL, and its size 0, when there is none.
 */
struct allocator_block_record allocator_internal_block_table_remove(struct allocator_block_table *table, const void *block);

#endif // BLOCK_TABLE_H
