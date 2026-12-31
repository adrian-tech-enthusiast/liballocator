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
 * @file groups_main.c
 * @brief A test program that runs its groups with allocator_counter_run_groups(), once with good
 *   groups, once with one that leaves a block, and once too late.
 */

/**
 * Ask the headers for fork() and waitpid(), which are POSIX and not C.
 */
#define _POSIX_C_SOURCE 200809L

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <test.h>
#include "../include/allocator.h"
#include "../include/allocator_counter_groups.h"

/**
 * The block that a group leaves.
 */
static void *left_block = NULL;

/**
 * Ask for a block, and free it.
 *
 * @return int
 *   EXIT_SUCCESS when there was one; otherwise EXIT_FAILURE.
 */
static int run_tidy_group(void) {
  void *block = allocator_allocate(1, 1);
  bool is_there = (block != NULL);
  allocator_free(block);
  return is_there ? EXIT_SUCCESS : EXIT_FAILURE;
}

/**
 * Ask for a block, and leave it.
 *
 * @return int
 *   EXIT_SUCCESS when there was one; otherwise EXIT_FAILURE.
 */
static int run_leaving_group(void) {
  left_block = allocator_allocate(1, 1);
  return (left_block != NULL) ? EXIT_SUCCESS : EXIT_FAILURE;
}

/**
 * Run groups that free all of their blocks.
 *
 * @return int
 *   The exit code of the program.
 */
static int run_tidy_program(void) {
  static const struct unit_test_group groups[] = {{"the first group", run_tidy_group}, {"the second group", run_tidy_group}};
  return allocator_counter_run_groups(groups, sizeof(groups) / sizeof(groups[0]));
}

/**
 * Run a group that leaves a block, and free it afterwards.
 *
 * @return int
 *   The exit code of the program.
 */
static int run_leaving_program(void) {
  static const struct unit_test_group groups[] = {{"a tidy group", run_tidy_group}, {"a group that leaves a block", run_leaving_group}};
  int exit_code = allocator_counter_run_groups(groups, sizeof(groups) / sizeof(groups[0]));
  allocator_free(left_block);
  return exit_code;
}

/**
 * Ask for a block before the groups run.
 *
 * @return int
 *   The exit code of the program.
 */
static int run_late_program(void) {
  static const struct unit_test_group groups[] = {{"a group that never runs", run_tidy_group}};
  void *block = allocator_allocate(1, 1);
  int exit_code = allocator_counter_run_groups(groups, sizeof(groups) / sizeof(groups[0]));
  allocator_free(block);
  return exit_code;
}

/**
 * Print how a program ended.
 *
 * @param const char *name
 *   Which one it was.
 * @param pid_t process
 *   Its process.
 *
 * @return bool
 *   True when it ended by itself.
 */
static bool show_end(const char *name, pid_t process) {
  int status = 0;
  pid_t found = waitpid(process, &status, 0);
  if (found != process || !WIFEXITED(status)) {
    return false;
  }
  const char *word = (WEXITSTATUS(status) == EXIT_SUCCESS) ? "EXIT_SUCCESS" : "EXIT_FAILURE";
  printf("%s: %s\n\n", name, word);
  return true;
}

/**
 * Run each program in a process of its own: a counter is installed once in each.
 *
 * @return int
 *   EXIT_SUCCESS when all of them came to their end; otherwise EXIT_FAILURE.
 */
int main(void) {
  int (*const programs[])(void) = {run_tidy_program, run_leaving_program, run_late_program};
  static const char *const names[] = {"Tidy groups", "A block is left", "The counter comes too late"};
  bool is_right = true;
  for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
    // What is printed already must not be printed by the new process too.
    if (fflush(stdout) != 0) {
      return EXIT_FAILURE;
    }
    pid_t process = fork();
    if (process == 0) {
      return programs[i]();
    }
    is_right = process > 0 && show_end(names[i], process) && is_right;
  }
  return is_right ? EXIT_SUCCESS : EXIT_FAILURE;
}
