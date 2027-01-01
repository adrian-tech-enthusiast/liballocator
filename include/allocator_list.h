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
 * @file allocator_list.h
 * @brief A list that grows with each item, when nobody knows how many will come.
 *
 * The items stand one behind the other in one block. When it is full, its room doubles, so many
 * items cost few new blocks. The first block has room for 16.
 *
 *   struct allocator_list squares;
 *   allocator_list_start(&squares, sizeof(int));
 *   for (int i = 0; i < 100; i++) {
 *     int *place = allocator_list_add(&squares);
 *     if (place == NULL) {
 *       allocator_list_free(&squares);
 *       return EXIT_FAILURE;
 *     }
 *     *place = i * i;
 *   }
 *   const int *numbers = squares.items;
 *   printf("%d\n", numbers[99]);
 *   allocator_list_free(&squares);
 *
 * Text has a better place in the buffer of libstr, which ends it with a zero byte.
 */

#ifndef ALLOCATOR_LIST_H
#define ALLOCATOR_LIST_H

#include <stddef.h>
#include "allocator_list_type.h"

#ifdef ALLOCATOR_FOR_ANALYZER // Only for gcc's analyzer: allocator_analyzer.h says how.
#include "allocator_analyzer_functions.h"
#endif

#ifndef ALLOCATOR_FOR_ANALYZER // For gcc's analyzer, these six stand in allocator_analyzer_functions.h.

/**
 * Start a list without items. It asks for no memory. A list that has items already is freed before
 * it is started again, or its memory is lost.
 *
 * @param struct allocator_list *list
 *   The list. NULL does nothing.
 * @param size_t item_size
 *   The bytes of one item, such as sizeof(struct point). With 0, allocator_list_add() refuses each
 *   item.
 */
void allocator_list_start(struct allocator_list *list, size_t item_size);

/**
 * Add one item at the end of a list, and give its place. The place holds any bytes until the
 * program writes the item. The next call can move all items, so nobody keeps the address.
 *
 * @param struct allocator_list *list
 *   The list, which was started.
 *
 * @return void*
 *   The place, which is items[count - 1]. A program gives it to a pointer of the item's type: int *
 *   for a list of int, and char ** for a list of texts. NULL when there is no memory, when the list
 *   is NULL, or when its items have a size of 0. The list is as it was then, and still has to be
 *   freed.
 */
void* allocator_list_add(struct allocator_list *list);

/**
 * Add several items at the end of a list with one call, and give the place of the first one. The
 * others stand behind it. It is for items that are there already, such as the bytes of a text: the
 * program copies them to the place.
 *
 * The room doubles here too, or becomes just as large as the items need when that is more. So a
 * program that knows how many items will come can take their room at the start: it adds them all,
 * and calls allocator_list_clear(), which keeps the memory.
 *
 * @param struct allocator_list *list
 *   The list, which was started.
 * @param size_t count
 *   How many items to add. 0 is refused, because no place could be given then.
 *
 * @return void*
 *   The place of the first new item. The next call can move all items, so nobody keeps the address.
 *   NULL when the count is 0, and where allocator_list_add() gives NULL. The list is as it was
 *   then.
 */
void* allocator_list_add_many(struct allocator_list *list, size_t count);

/**
 * Take one item out of a list. Each item behind it moves up by one place, so they keep their order,
 * and their addresses change. The list keeps its memory for the next items. What the item points to
 * isn't freed.
 *
 * @param struct allocator_list *list
 *   The list. NULL does nothing.
 * @param size_t index
 *   The place of the item, from 0. A place behind the last item does nothing.
 */
void allocator_list_remove(struct allocator_list *list, size_t index);

/**
 * Take all items out of a list, and keep its memory for the next ones. What the items point to
 * isn't freed.
 *
 * @param struct allocator_list *list
 *   The list. NULL does nothing.
 */
void allocator_list_clear(struct allocator_list *list);

/**
 * Free the memory of a list. It has no items then, and can take new ones of the same size. What the
 * items point to isn't freed.
 *
 * @param struct allocator_list *list
 *   The list, also an empty one. NULL does nothing.
 */
void allocator_list_free(struct allocator_list *list);

#endif // ALLOCATOR_FOR_ANALYZER

#endif // ALLOCATOR_LIST_H
