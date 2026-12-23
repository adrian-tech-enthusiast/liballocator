/**
 * @file allocator.h
 * @brief Allocate, resize and free the memory of a program in one place, which
 *   the program can replace.
 *
 * Nothing is added to a block, before it or after it, and its bytes are not
 * set. So AddressSanitizer and Valgrind see exactly the block that the program
 * asked for.
 */
#ifndef ALLOCATOR_H
#define ALLOCATOR_H

#include <stddef.h>

#ifdef __STDC_NO_ATOMICS__
#error "liballocator needs a compiler that has the atomics of C11, <stdatomic.h>."
#endif

/**
 * Where the blocks come from: three functions, and what they get.
 *
 * A program that brings its own fills one of these, and gives it to
 * allocator_set(). The functions must be safe with threads when the program has
 * several, and must not call the functions of this library.
 */
struct allocator {

  /**
   * Gives a block that is aligned for every type, or NULL. The size in bytes is
   * never 0.
   *
   * @var void *(*allocate)(size_t size, void *context).
   */
  void *(*allocate)(size_t size, void *context);

  /**
   * Gives a block another size, as realloc() does: it may move, and keeps the
   * bytes that fit into both sizes. When it gives NULL, the old block is as it
   * was. The block is never NULL, and the size in bytes never 0.
   *
   * @var void *(*resize)(void *block, size_t size, void *context).
   */
  void *(*resize)(void *block, size_t size, void *context);

  /**
   * Frees a block. It is never NULL.
   *
   * @var void (*free)(void *block, void *context).
   */
  void (*free)(void *block, void *context);

  /**
   * Handed to each of the three as it is.
   *
   * @var void *context.
   */
  void *context;
};

/**
 * Set the program's own allocator, once, in place of malloc(), realloc() and
 * free().
 *
 * Call it at the start of the program, before the first block and the first
 * thread. The first request for a block closes the choice, because that block
 * would later go back to the wrong allocator. It closes it also when there is no
 * block to give, as in a build without malloc(). Only a request with a wrong
 * size, which is refused, leaves it open.
 *
 * @param const struct allocator *allocator
 *   The allocator. It is copied; what its context points to has to stay as long
 *   as the program uses memory.
 *
 * @return int
 *   0 when it is set. 1 when it is NULL or lacks a function, or when the choice
 *   is closed: nothing changes then.
 */
int allocator_set(const struct allocator *allocator);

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
 *   there is no memory left. In a build without malloc(), also when no allocator
 *   is set.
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
