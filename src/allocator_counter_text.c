/**
 * @file allocator_counter_text.c
 * @brief Put the report of a run into words. It has a file of its own, because only this one needs
 *   snprintf(): a program without the function doesn't link it from the static library.
 */

#include <num.h>
#include <stdio.h>
#include <string.h>
#include "../include/allocator_counter.h"

/**
 * Room for the words about another number: 12 letters, a number of up to 20 digits, and the
 * closing NUL.
 */
#define WANTED_SIZE 33

/**
 * Room for the words about wrong rounds: 37 letters, two such numbers, and the closing NUL.
 */
#define ROUNDS_SIZE 78

/**
 * Copy a text, and cut it when there is less room.
 *
 * @param const char *source
 *   The text.
 * @param char *text
 *   Receives the copy.
 * @param size_t size
 *   The number of bytes there, 1 or more.
 */
static void copy_text(const char *source, char *text, size_t size) {
  size_t length = strlen(source);
  size_t kept_length = num_smaller_size(length, size - 1);
  memcpy(text, source, kept_length);
  text[kept_length] = '\0';
}

/** {@inheritdoc} */
int allocator_counter_describe(const struct allocator_counter_report *report, size_t request_count, char *text, size_t size) {
  if (report == NULL || text == NULL || size == 0) {
    return 0;
  }

  // Each array has room for the largest numbers, so none of these texts is cut.
  char wanted[WANTED_SIZE] = "";
  if (report->failed_count != request_count) {
    (void)snprintf(wanted, sizeof(wanted), " instead of %zu", request_count);  // It fits.
  }
  char rounds[ROUNDS_SIZE] = "";
  if (report->wrong_count > 0) {
    (void)snprintf(rounds, sizeof(rounds), "; wrong rounds: %zu, the first is round %zu", report->wrong_count, report->first_wrong);  // It fits.
  }
  char words[ALLOCATOR_COUNTER_TEXT_SIZE];
  (void)snprintf(words, sizeof(words), "requests for memory that fail in turn: %zu%s%s", report->failed_count, wanted, rounds);  // It fits.

  copy_text(words, text, size);
  return report->failed_count == request_count && report->wrong_count == 0;
}
