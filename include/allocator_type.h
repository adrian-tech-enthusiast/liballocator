/**
 * @file allocator_type.h
 * @brief The type of an allocator, without the functions of allocator.h.
 *
 * The other headers include this one, and a program needs none of its own. The
 * counter and the arena leave allocator.h to the program, because for gcc's
 * analyzer another header takes its place.
 */
#ifndef ALLOCATOR_TYPE_H
#define ALLOCATOR_TYPE_H

#include <stddef.h>

/**
 * Where the blocks come from: three functions, and what they get.
 *
 * A program that brings its own fills one of these, and gives it to
 * allocator_set(). The functions must be safe with threads when the program has
 * several, and must not call the functions of this library.
 */
struct allocator {

  /**
   * Gives a block, aligned like one of malloc(), or NULL. The size in bytes is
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
   * The name isn't "free": C lets free() be a macro, and a tool that looks for
   * leaks can make it one. A call of a field with that name wouldn't compile.
   *
   * @var void (*release)(void *block, void *context).
   */
  void (*release)(void *block, void *context);

  /**
   * Handed to each of the three as it is.
   *
   * @var void *context.
   */
  void *context;
};

#endif // ALLOCATOR_TYPE_H
