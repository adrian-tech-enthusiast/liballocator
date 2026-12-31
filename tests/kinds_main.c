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
 * @file kinds_main.c
 * @brief A program that installs each kind of allocator, as a program does at its start.
 */

/**
 * Ask the headers for fork() and waitpid(), which are POSIX and not C.
 */
#define _POSIX_C_SOURCE 200809L

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include "../include/allocator.h"
#include "../include/allocator_arena.h"
#include "../include/allocator_counter_limits.h"
#include "../include/allocator_pool.h"
#include "../include/allocator_stress.h"
#include "../include/allocator_strict.h"

/**
 * One allocator of each kind, and an array for those that need one.
 */
struct test_kinds {

  /**
   * A counter that measures.
   *
   * @var struct allocator_counter counter.
   */
  struct allocator_counter counter;

  /**
   * A strict allocator.
   *
   * @var struct allocator_strict strict.
   */
  struct allocator_strict strict;

  /**
   * A stress allocator.
   *
   * @var struct allocator_stress stress.
   */
  struct allocator_stress stress;

  /**
   * An arena.
   *
   * @var struct allocator_arena arena.
   */
  struct allocator_arena arena;

  /**
   * A pool.
   *
   * @var struct allocator_pool pool.
   */
  struct allocator_pool pool;

  /**
   * The array of the arena or the pool: only one of them is installed.
   *
   * @var _Alignas(max_align_t) unsigned char memory[1024].
   */
  _Alignas(max_align_t) unsigned char memory[1024];
};

/**
 * Install one kind of allocator.
 *
 * @param struct test_kinds *kinds
 *   Where it stands.
 * @param bool is_right
 *   True for the right call; false for one with NULL in place of the allocator.
 *
 * @return enum allocator_status
 *   What the call gave.
 */
typedef enum allocator_status test_install_function(struct test_kinds *kinds, bool is_right);

/**
 * Give a number that grows with the first block that comes from an allocator.
 *
 * @param const struct test_kinds *kinds
 *   Where the allocator stands.
 *
 * @return size_t
 *   The number, which is 0 before.
 */
typedef size_t test_use_function(const struct test_kinds *kinds);

/**
 * What the program does with one kind.
 */
struct test_kind {

  /**
   * The name of the call.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * Installs it.
   *
   * @var test_install_function *install.
   */
  test_install_function *install;

  /**
   * Tells how much it was used.
   *
   * @var test_use_function *use.
   */
  test_use_function *use;
};

/** {@inheritdoc} */
static enum allocator_status install_measuring(struct test_kinds *kinds, bool is_right) {
  struct allocator_counter *counter = is_right ? &kinds->counter : NULL;
  return allocator_counter_install_measuring(counter);
}

/** {@inheritdoc} */
static enum allocator_status install_strict(struct test_kinds *kinds, bool is_right) {
  struct allocator_strict *strict = is_right ? &kinds->strict : NULL;
  return allocator_strict_install(strict, 1000);
}

/** {@inheritdoc} */
static enum allocator_status install_stress(struct test_kinds *kinds, bool is_right) {
  struct allocator_stress *stress = is_right ? &kinds->stress : NULL;
  return allocator_stress_install(stress);
}

/** {@inheritdoc} */
static enum allocator_status install_arena(struct test_kinds *kinds, bool is_right) {
  struct allocator_arena *arena = is_right ? &kinds->arena : NULL;
  return allocator_arena_install(arena, kinds->memory, sizeof(kinds->memory));
}

/** {@inheritdoc} */
static enum allocator_status install_pool(struct test_kinds *kinds, bool is_right) {
  struct allocator_pool *pool = is_right ? &kinds->pool : NULL;
  return allocator_pool_install(pool, 32, kinds->memory, sizeof(kinds->memory));
}

/** {@inheritdoc} */
static size_t use_of_measuring(const struct test_kinds *kinds) {
  return allocator_counter_bytes(&kinds->counter);
}

/** {@inheritdoc} */
static size_t use_of_strict(const struct test_kinds *kinds) {
  return kinds->strict.request_count;
}

/** {@inheritdoc} */
static size_t use_of_stress(const struct test_kinds *kinds) {
  return kinds->stress.request_count;
}

/** {@inheritdoc} */
static size_t use_of_arena(const struct test_kinds *kinds) {
  return allocator_arena_needed_size(&kinds->arena);
}

/** {@inheritdoc} */
static size_t use_of_pool(const struct test_kinds *kinds) {
  return allocator_pool_needed_blocks(&kinds->pool);
}

/**
 * Print what a call gave.
 *
 * @param const struct test_kind *kind
 *   The kind that was installed.
 * @param const char *when
 *   Which call it was.
 * @param enum allocator_status status
 *   What it gave.
 */
static void show_status(const struct test_kind *kind, const char *when, enum allocator_status status) {
  const char *text = allocator_status_text(status);
  printf("%s %s: %s\n", kind->name, when, text);
}

/**
 * Print a sentence that has to be true.
 *
 * @param const struct test_kind *kind
 *   The kind that it is about.
 * @param const char *sentence
 *   The sentence.
 * @param bool is_true
 *   True when it is.
 */
static void show_answer(const struct test_kind *kind, const char *sentence, bool is_true) {
  const char *word = is_true ? "yes" : "no";
  printf("%s: %s: %s\n", kind->name, sentence, word);
}

/**
 * Tell whether two pieces of memory have the same bytes, also those that no field uses.
 *
 * @param const void *first
 *   The first one.
 * @param const void *second
 *   The second one.
 * @param size_t size
 *   How many bytes each one has.
 *
 * @return bool
 *   True when they have.
 */
static bool are_same_bytes(const void *first, const void *second, size_t size) {
  return memcmp(first, second, size) == 0;
}

/**
 * Install an allocator while one is in use: the same one again, and another one. Neither
 * changes a byte.
 *
 * @param const struct test_kind *kind
 *   The kind.
 * @param struct test_kinds *used
 *   Where the one in use stands.
 */
static void install_late(const struct test_kind *kind, struct test_kinds *used) {
  static struct test_kinds used_before;
  static struct test_kinds late;
  static struct test_kinds late_before;
  memcpy(&used_before, used, sizeof(used_before));
  enum allocator_status second_status = kind->install(used, true);
  enum allocator_status late_status = kind->install(&late, true);
  show_status(kind, "a second time", second_status);
  show_status(kind, "for another one", late_status);
  bool is_used_same = are_same_bytes(&used_before, used, sizeof(used_before));
  bool is_late_same = are_same_bytes(&late_before, &late, sizeof(late_before));
  show_answer(kind, "the one in use is as it was", is_used_same);
  show_answer(kind, "the other one is as it was", is_late_same);
}

/**
 * Install one kind of allocator, and take a block. An allocator is set once in a program, so
 * this runs in a process of its own.
 *
 * @param const struct test_kind *kind
 *   The kind.
 *
 * @return int
 *   EXIT_SUCCESS when there was a block; otherwise EXIT_FAILURE.
 */
static int try_kind(const struct test_kind *kind) {
  static struct test_kinds used;
  enum allocator_status null_status = kind->install(&used, false);
  show_status(kind, "for NULL", null_status);

  // The refused call has left the choice open.
  enum allocator_status status = kind->install(&used, true);
  show_status(kind, "after that", status);
  size_t use_before = kind->use(&used);
  void *block = allocator_allocate(1, 20);
  if (block == NULL) {
    return EXIT_FAILURE;
  }
  size_t use_after = kind->use(&used);
  show_answer(kind, "a block comes from it", use_before == 0 && use_after > 0);
  install_late(kind, &used);
  allocator_free(block);
  return EXIT_SUCCESS;
}

/**
 * Wait for a process.
 *
 * @param pid_t process
 *   Its number.
 *
 * @return bool
 *   True when it ended with EXIT_SUCCESS.
 */
static bool wait_for(pid_t process) {
  int status = 0;
  pid_t found = waitpid(process, &status, 0);
  return found == process && WIFEXITED(status) && WEXITSTATUS(status) == EXIT_SUCCESS;
}

/**
 * Install each kind in a process of its own.
 *
 * @return int
 *   EXIT_SUCCESS when each of them has given a block; otherwise EXIT_FAILURE.
 */
int main(void) {
  static const struct test_kind kinds[] = {
    {.name = "allocator_counter_install_measuring()", .install = install_measuring, .use = use_of_measuring},
    {.name = "allocator_strict_install()", .install = install_strict, .use = use_of_strict},
    {.name = "allocator_stress_install()", .install = install_stress, .use = use_of_stress},
    {.name = "allocator_arena_install()", .install = install_arena, .use = use_of_arena},
    {.name = "allocator_pool_install()", .install = install_pool, .use = use_of_pool},
  };
  bool is_right = true;
  for (size_t i = 0; i < sizeof(kinds) / sizeof(kinds[0]); i++) {
    // What is printed already must not be printed by the new process too.
    if (fflush(stdout) != 0) {
      return EXIT_FAILURE;
    }
    pid_t process = fork();
    if (process == 0) {
      return try_kind(&kinds[i]);
    }
    is_right = process > 0 && wait_for(process) && is_right;
  }
  return is_right ? EXIT_SUCCESS : EXIT_FAILURE;
}
