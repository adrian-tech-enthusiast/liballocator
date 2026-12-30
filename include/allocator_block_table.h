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
 * @file allocator_block_table.h
 * @brief The blocks that an allocator of this library gave, in a table beside them.
 *
 * No program calls anything here. The structs of other headers hold such a
 * table, and the program declares those, so the compiler has to know its size.
 */

#ifndef ALLOCATOR_BLOCK_TABLE_H
#define ALLOCATOR_BLOCK_TABLE_H

#include <stdatomic.h>
#include <stddef.h>

/**
 * What is known of one block. Only the library sees its fields.
 */
struct allocator_block_record;

/**
 * A table from the address of a block to its record. Its fields are for the
 * library only.
 */
struct allocator_block_table {

  /**
   * The places, each with a record or empty. NULL while there is no block.
   *
   * @var struct allocator_block_record *records.
   */
  struct allocator_block_record *records;

  /**
   * How many places there are: 0, or a power of 2.
   *
   * @var size_t capacity.
   */
  size_t capacity;

  /**
   * How many places are reserved, each for a block that is there or that comes.
   *
   * @var size_t reserved_count.
   */
  size_t reserved_count;

  /**
   * Set while a thread reads or changes the table.
   *
   * @var atomic_flag lock.
   */
  atomic_flag lock;
};

#endif // ALLOCATOR_BLOCK_TABLE_H
