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
 * @file allocator_list_type.h
 * @brief What a list is made of. allocator_list.h includes it, and says how to use one.
 */

#ifndef ALLOCATOR_LIST_TYPE_H
#define ALLOCATOR_LIST_TYPE_H

#include <stddef.h>

/**
 * A list. A program may read its fields, and only the functions of allocator_list.h change them.
 */
struct allocator_list {

  /**
   * The items, or NULL while there was none. A program gives this address to a pointer of their own
   * type, and takes it again after each allocator_list_add(), which can move them.
   *
   * @var void *items.
   */
  void *items;

  /**
   * The number of items.
   *
   * @var size_t count.
   */
  size_t count;

  /**
   * The number of items that the block has room for.
   *
   * @var size_t capacity.
   */
  size_t capacity;

  /**
   * The bytes of one item.
   *
   * @var size_t item_size.
   */
  size_t item_size;
};

#endif // ALLOCATOR_LIST_TYPE_H
