/**
 * @file allocator.h
 * @brief Allocate, resize and free the memory of a program in one place.
 *
 * Nothing is added to a block, before it or after it, and its bytes are not
 * set. So AddressSanitizer and Valgrind see exactly the block that the program
 * asked for.
 */
#ifndef ALLOCATOR_H
#define ALLOCATOR_H

#include <stddef.h>

#ifndef ALLOCATOR_FOR_ANALYZER // For gcc's analyzer, they stand in allocator_analyzer.h.

/**
 * Allocate a block for a number of items.
 *
 * @param size_t count
 *   The number of items. 0 is refused.
 * @param size_t size
 *   The size of one item. 0 is refused.
 *
 * @return void*
 *   The block, aligned for every type, which allocator_free() frees. NULL when
 *   a number is 0, the items together are larger than a size_t can say, or
 *   there is no memory left.
 */
void *allocator_allocate(size_t count, size_t size);

/**
 * Give a block another size. It may move, and then the old address is no longer
 * valid. The bytes that fit into both sizes stay the same.
 *
 * @param void *block
 *   The block, or NULL to allocate a new one.
 * @param size_t count
 *   The number of items. 0 is refused.
 * @param size_t size
 *   The size of one item. 0 is refused.
 *
 * @return void*
 *   The block with its new size. NULL when allocator_allocate() would give it:
 *   the old block is then as it was, and still has to be freed.
 */
void *allocator_resize(void *block, size_t count, size_t size);

/**
 * Free a block.
 *
 * @param void *block
 *   A block of this library, or NULL to do nothing.
 */
void allocator_free(void *block);

#endif // ALLOCATOR_FOR_ANALYZER

#endif // ALLOCATOR_H
