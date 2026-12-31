#!/bin/bash
#
# +----------------------------------------------------------------------+
# | Copyright 2026 Adrián Morelos                                        |
# +----------------------------------------------------------------------+
# | This source file is subject to the Apache License 2.0 that is        |
# | bundled with this package in the file LICENSE, and is available      |
# | through the World Wide Web at                                        |
# | <https://www.apache.org/licenses/LICENSE-2.0>.                       |
# |                                                                      |
# | SPDX-License-Identifier: Apache-2.0                                  |
# +----------------------------------------------------------------------+
# | Author: Adrián Morelos <https://github.com/adrian-tech-enthusiast>   |
# +----------------------------------------------------------------------+

# @file planted_mistakes.sh
# @brief Checks that a memory mistake is still found when the memory comes from
#   this library.
#
# Each program in planted/ makes one mistake with a block. It is run under gcc's
# sanitizers and under Valgrind, and read by gcc's analyzer with
# allocator_analyzer.h in the place of allocator.h. Each of the three has to name
# the mistake, or to say nothing where the table has no words: AddressSanitizer
# doesn't see a value that nobody set, for example. The programs without a mistake
# must pass all three.
#
# It needs the header of libnum, which .github/build.sh fetches for the library.
#
# Environment:
#   DEV_PREFIX  a folder that holds it already, as for .github/build.sh
#
# @usage
#   .github/build.sh && .github/checks/planted_mistakes.sh

COMPILER=${CC:-gcc};
# The planted mistakes give warnings, which nobody has to read.
BASE_FLAGS=(-std=c11 -g -O0 -w);
# A warning is an error, so that the exit code tells. gcc keeps a warning to
# itself when its line holds a macro of a system header, as "return NULL;" does,
# unless it is told not to.
ANALYZER_FLAGS=(-std=c11 -O0 -fanalyzer -Werror -Wsystem-headers);
# Where .github/build.sh has libnum: where it puts it itself, or in DEV_PREFIX.
PINS_PATH=build/deps/unit-tests;
if [ -n "${DEV_PREFIX:-}" ]; then
  PINS_PATH=$(readlink -f "$DEV_PREFIX");
fi;

# <program> | <the sanitizers' words> | <Valgrind's words> | <the analyzer's words>
MISTAKES=(
  'no_mistake|||'
  'growing_arrays|||'
  'leak|LeakSanitizer: detected memory leaks|definitely lost|analyzer-malloc-leak'
  'leak_behind_other_headers|LeakSanitizer: detected memory leaks|definitely lost|analyzer-malloc-leak'
  'leak_of_a_growing_array|LeakSanitizer: detected memory leaks|definitely lost|analyzer-malloc-leak'
  'leak_of_a_typed_array|LeakSanitizer: detected memory leaks|definitely lost|analyzer-malloc-leak'
  'double_free|attempting double-free|Invalid free|analyzer-double-free'
  'use_after_free|heap-use-after-free|Invalid read|analyzer-use-after-free'
  'use_after_resize|heap-use-after-free|Invalid read|analyzer-use-after-free'
  'write_past_end|heap-buffer-overflow|Invalid write|analyzer-out-of-bounds'
  'read_past_end|heap-buffer-overflow|Invalid read|analyzer-out-of-bounds'
  'read_before_set||uninitialised value|analyzer-use-of-uninitialized-value'
  'no_null_check|||analyzer-possible-null-dereference'
);

# Function to end the script with a message.
#
# Arguments:
#   $1 - What failed.
#
# Usage:
#   fail "Valgrind is not installed.";
fail() {
  local message=$1;
  echo "Error: $message" >&2;
  exit 1;
}

# Function to compare what a check said with what it has to say. It counts a
# wrong answer in FAILURE_COUNT.
#
# Arguments:
#   $1 - The program.
#   $2 - The check.
#   $3 - The check's words for the mistake; empty when it has to say nothing.
#   $4 - The check's exit code.
#   $5 - The file with what the check said.
#
# Usage:
#   compare leak Valgrind 'definitely lost' "$exit_code" "$output_file";
compare() {
  local program=$1;
  local check=$2;
  local words=$3;
  local exit_code=$4;
  local output_file=$5;
  if [ -z "$words" ] && [ "$exit_code" -eq 0 ] && [ ! -s "$output_file" ]; then
    echo "[Passed] $program, $check: nothing to say.";
    return;
  fi;
  if [ -n "$words" ] && [ "$exit_code" -ne 0 ] && grep -qF -e "$words" "$output_file"; then
    echo "[Passed] $program, $check: $words.";
    return;
  fi;
  echo "[Failed] $program, $check: ended with $exit_code, and has to say \"$words\", or nothing without words. This came:";
  cat "$output_file";
  FAILURE_COUNT=$((FAILURE_COUNT + 1));
}

# Function to compile a program with the library.
#
# Arguments:
#   $1 - The program.
#   $2 - The file to write.
#   $3... - More flags.
#
# Usage:
#   compile leak "$BUILD_PATH/leak.app" -fsanitize=address;
compile() {
  local program=$1;
  local program_file=$2;
  shift 2;
  "$COMPILER" "${BASE_FLAGS[@]}" "$@" -Iinclude -I"$PINS_PATH/include" -o "$program_file" "$PLANTED_PATH/$program.c" src/*.c;
  if [ $? -ne 0 ]; then
    fail "$program did not compile.";
  fi;
}

# Find the library's folder, and start with an empty folder for the programs.
script_path=$(readlink -f "$0");
checks_path=$(dirname "$script_path");
PLANTED_PATH="$checks_path/planted";
cd "$checks_path/../.." || exit 1;
if [ ! -f "$PINS_PATH/include/num.h" ]; then
  fail "num.h is not in $PINS_PATH/include. Without DEV_PREFIX, .github/build.sh puts it there.";
fi;
if ! command -v valgrind > /dev/null; then
  fail "Valgrind is not installed.";
fi;
BUILD_PATH="$PWD/build/planted-mistakes";
rm -rf "$BUILD_PATH" && mkdir -p "$BUILD_PATH";
if [ $? -ne 0 ]; then
  fail "cannot clean up $BUILD_PATH.";
fi;

# For the analyzer, <allocator.h> is a file that includes allocator_analyzer.h.
mkdir "$BUILD_PATH/include" && printf '#include "%s"\n' "$PWD/include/allocator_analyzer.h" > "$BUILD_PATH/include/allocator.h";
if [ $? -ne 0 ]; then
  fail "cannot write $BUILD_PATH/include/allocator.h.";
fi;

FAILURE_COUNT=0;
for mistake in "${MISTAKES[@]}"; do
  IFS='|' read -r program sanitizer_words valgrind_words analyzer_words <<< "$mistake";
  output_file="$BUILD_PATH/$program.txt";

  # The sanitizers.
  compile "$program" "$BUILD_PATH/$program.sanitizers.app" -fsanitize=address,undefined -fno-sanitize-recover=all;
  "$BUILD_PATH/$program.sanitizers.app" > "$output_file" 2>&1;
  compare "$program" 'the sanitizers' "$sanitizer_words" $? "$output_file";

  # Valgrind.
  compile "$program" "$BUILD_PATH/$program.valgrind.app";
  valgrind --quiet --error-exitcode=9 --leak-check=full "$BUILD_PATH/$program.valgrind.app" > "$output_file" 2>&1;
  compare "$program" 'Valgrind' "$valgrind_words" $? "$output_file";

  # The analyzer.
  "$COMPILER" -I"$BUILD_PATH/include" -Iinclude "${ANALYZER_FLAGS[@]}" -c -o /dev/null "$PLANTED_PATH/$program.c" > "$output_file" 2>&1;
  compare "$program" 'the analyzer' "$analyzer_words" $? "$output_file";
done;

# With ALLOCATOR_FOR_ANALYZER, the analyzer needs no other file.
output_file="$BUILD_PATH/macro.txt";
"$COMPILER" -DALLOCATOR_FOR_ANALYZER -Iinclude "${ANALYZER_FLAGS[@]}" -c -o /dev/null "$PLANTED_PATH/leak.c" > "$output_file" 2>&1;
compare 'leak' 'the analyzer with ALLOCATOR_FOR_ANALYZER' 'analyzer-malloc-leak' $? "$output_file";

# When allocator.h comes first, the analyzer would see the ordinary functions.
output_file="$BUILD_PATH/order.txt";
"$COMPILER" -I"$BUILD_PATH/include" -Iinclude -include "$PWD/include/allocator.h" "${ANALYZER_FLAGS[@]}" -c -o /dev/null "$PLANTED_PATH/leak.c" > "$output_file" 2>&1;
compare 'leak' 'allocator.h before allocator_analyzer.h' 'include allocator_analyzer.h before allocator.h' $? "$output_file";

# A program without a line in the table was never tried.
planted_files=("$PLANTED_PATH"/*.c);
if [ "${#planted_files[@]}" -ne "${#MISTAKES[@]}" ]; then
  fail "planted/ has ${#planted_files[@]} programs, and the table ${#MISTAKES[@]} lines.";
fi;
if [ "$FAILURE_COUNT" -gt 0 ]; then
  fail "$FAILURE_COUNT of the answers above are wrong.";
fi;
echo 'Every planted mistake is found.';
