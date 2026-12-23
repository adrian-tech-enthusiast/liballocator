#!/bin/bash
#
# @file smaller_alignment.sh
# @brief Checks the arena as on a machine that aligns to 8 bytes, not to 16.
#
# A long double of 8 bytes gives such a machine: Apple's ARM computers have it,
# and gcc makes it on a PC with -mlong-double-64. What stands before a block of
# the arena is larger than the alignment then. The arena gets many calls, under
# gcc's sanitizers.
#
# It needs libprng and libtest, which .github/build.sh fetches for the unit tests.
#
# @usage
#   .github/build.sh && .github/checks/smaller_alignment.sh

COMPILER=${CC:-gcc};
FLAGS=(-std=c11 -O1 -g -Wall -Wextra -Werror -pedantic-errors -mlong-double-64);
SANITIZER_FLAGS=(-fsanitize=address,undefined -fno-sanitize-recover=all);
# A mistake in the arena's sizes can make a call go on without end.
SECONDS_LIMIT=300;
# What the program needs from the tests.
TEST_SOURCES=(tests/chosen_allocator.c tests/peak_calls.c tests/random_calls.c);
# Where .github/build.sh puts the libraries that only the tests need.
PINS_PATH=build/deps/unit-tests/tests;

# Function to end the script with a message.
#
# Arguments:
#   $1 - What failed.
#
# Usage:
#   fail "arena.c did not compile.";
fail() {
  local message=$1;
  echo "Error: $message" >&2;
  exit 1;
}

# Find the library's folder, and start with an empty folder for the program.
script_path=$(readlink -f "$0");
checks_path=$(dirname "$script_path");
cd "$checks_path/../.." || exit 1;
if [ ! -d "$PINS_PATH" ]; then
  fail "libprng and libtest are not in $PINS_PATH: run .github/build.sh first.";
fi;
PIN_FLAGS=(-I"$PINS_PATH/include" -L"$PINS_PATH/lib" -Wl,-rpath-link,"$PINS_PATH/lib" -lprng -ltest);
build_path="$PWD/build/smaller-alignment";
rm -rf "$build_path" && mkdir -p "$build_path";
if [ $? -ne 0 ]; then
  fail "cannot clean up $build_path.";
fi;

"$COMPILER" "${FLAGS[@]}" "${SANITIZER_FLAGS[@]}" -o "$build_path/arena.app" .github/checks/smaller_alignment/arena.c "${TEST_SOURCES[@]}" src/*.c "${PIN_FLAGS[@]}";
if [ $? -ne 0 ]; then
  fail "arena.c did not compile.";
fi;
LD_LIBRARY_PATH="$PINS_PATH/lib" timeout "$SECONDS_LIMIT" "$build_path/arena.app";
if [ $? -ne 0 ]; then
  fail "the arena makes a mistake where the alignment is 8 bytes, or doesn't come to an end.";
fi;
echo 'The arena works with an alignment of 8 bytes.';
