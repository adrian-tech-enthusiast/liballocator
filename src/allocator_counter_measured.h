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
 * @file allocator_counter_measured.h
 * @brief The requests of a counter that measures its blocks, for the library only.
 */

#ifndef ALLOCATOR_COUNTER_MEASURED_H
#define ALLOCATOR_COUNTER_MEASURED_H

#include "../include/allocator_counter.h"

/**
 * Allocate a block, and measure it.
 *
 * @param struct allocator_counter *counter
 *   The counter, which measures.
 * @param size_t size
 *   The size in bytes.
 *
 * @return void*
 *   The source's block, or NULL.
 */
void* allocator_internal_counter_allocate_measured(struct allocator_counter *counter, size_t size);

/**
 * Give a block another size, and measure it.
 *
 * Its record is taken out before the source is asked: as soon as the source has moved
 * the block, another thread can get the old address.
 *
 * @param struct allocator_counter *counter
 *   The counter, which measures.
 * @param void *block
 *   The block.
 * @param size_t size
 *   The new size in bytes.
 *
 * @return void*
 *   The source's block, or NULL, and then the old one is as it was.
 */
void* allocator_internal_counter_resize_measured(struct allocator_counter *counter, void *block, size_t size);

/**
 * Free a block, and measure it no more.
 *
 * @param struct allocator_counter *counter
 *   The counter, which measures.
 * @param void *block
 *   The block.
 */
void allocator_internal_counter_free_measured(struct allocator_counter *counter, void *block);

#endif // ALLOCATOR_COUNTER_MEASURED_H
