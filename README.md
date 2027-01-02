# liballocator

| **Language** | **Coverage** |
|---|---|
| ![C11](.github/language.svg) | [![coverage](.github/coverage.svg)](https://github.com/adrian-tech-enthusiast/liballocator/actions/workflows/unit-tests.yml) |

A C library for all memory of a program: one place that allocates, resizes and frees, and that a
program can replace. It stands before the memory functions of C
([ISO/IEC 9899:2011](https://www.iso.org/standard/57853.html), section 7.22.3).

## Features

- **Four functions** take the place of `malloc()`, `calloc()`, `realloc()` and `free()`.
- **The size is checked:** you give the number of items and the size of one. A 0 is refused, and so
  is a product that is too large for a `size_t`. Otherwise it would wrap around, and the block would
  be too short. Two more functions work out a size that has several parts.
- **An array that grows:** one call makes room for the next item, and doubles the array when it is
  full.
- **An object with several arrays** names each one once: two calls make and free them all.
- **Blocks that overlap** are found with one call, before a result is written over a value that is
  still needed: two blocks, or all arrays of a function at once.
- **Every refusal has a reason:** a call that can fail gives an `enum allocator_status`, with a
  sentence for each value. A wrong argument, no memory, a size that doesn't fit, and an allocator
  that comes too late aren't the same.
- **`allocator_free()` leaves `errno` as it was,** whatever the allocator behind it does. So you can
  free your memory first, and then say why a file couldn't be opened.
- **Your own allocator,** set with one call: every library that allocates here uses it too.
- **Without `malloc()`:** a device that has none builds the library without it, and takes its blocks
  from one array of a fixed size.
- **A pool** gives and frees blocks of one size in the same few steps, however many there are.
  Several pools behind each other serve several sizes.
- **For tests,** in a second library: a counter says how many blocks are left, makes a chosen call
  fail, or lets each one fail in turn. A strict allocator brings mistakes to light that `malloc()`
  hides, and one call runs a job under every way that memory can fail.
- **The worst case is known before the start:** the counter measures the most bytes that a program
  has in use at the same time, and can set a limit for them.
- **A finished program gets nothing that only tests need.** The counter, the strict and the stress
  allocator are the library `liballocator_test`, from the same repository and release.
- **Nothing is added to a block,** unless you choose the strict allocator. AddressSanitizer and
  Valgrind see it as it is, and find a leak, a block that is freed twice, or one byte too many.
- **gcc's static analyzer sees through it,** with a small header for that check.
- **No dependencies:** a program needs only plain C11 and its standard library. Only the build of
  the library needs one more header, of libnum.

## Standards and papers

| Source | What the library takes from it | Where |
|---|---|---|
| [ISO/IEC 9899:2011](https://www.iso.org/standard/57853.html), "Programming languages - C", sections 7.22.3.3 to 7.22.3.5 | what `free()`, `malloc()` and `realloc()` may do: a new block holds any bytes, a new size may move it, and a freed one may not be used | `allocator_strict_functions()` |
| [POSIX.1-2024](https://pubs.opengroup.org/onlinepubs/9799919799/functions/free.html), `free()` | freeing a block doesn't change `errno` | `allocator_free()` |
| [How SQLite Is Tested](https://www.sqlite.org/testing.html), section 3.1, "Out-Of-Memory Testing" | a job runs again and again, and each time a later request fails: once alone, and once with all after it | `allocator_stress_run()` |
| [Fast splittable pseudorandom number generators](https://doi.org/10.1145/2660193.2660195), Steele, Lea and Flood, 2014, with the [reference code](https://prng.di.unimi.it/splitmix.c) of Sebastiano Vigna | SplitMix64, the generator that says which requests fail in a random round | `allocator_stress_run()` |
| [The Linux kernel documentation](https://docs.kernel.org/process/deprecated.html#open-coded-arithmetic-in-allocator-arguments), "open-coded arithmetic in allocator arguments" | sizes are worked out by functions, not by hand, and a result that doesn't fit becomes the largest number there is: the kernel's `size_mul()` and `size_add()` | `allocator_size_multiply()`, `allocator_size_add()` |
| [The Linux manual](https://man7.org/linux/man-pages/man3/malloc.3.html), `malloc(3)` | no block has more than `PTRDIFF_MAX` bytes, because the distance of two places in it would overflow | `allocator_is_possible()` |
| [Fast Efficient Fixed-Size Memory Pool: No Loops and No Overhead](https://arxiv.org/abs/2210.16471), Ben Kenwright, 2022 | the free blocks are a list inside themselves, and the start of a pool touches none of them. There, each call adds one unused block to the list; here, a new block is only taken when no freed one is left. The alignment and the pools behind each other are ours | `allocator_pool_start()`, `allocator_pool_functions()` |

- **The code is our own,** in plain C11. The kernel has more: `size_sub()` subtracts, and others
  work out the size of a struct with an array at its end.
- **C23 has checked arithmetic too:** `ckd_mul()` and `ckd_add()` in `<stdckdint.h>` (ISO/IEC
  9899:2024, section 7.20). They give a sign that the result didn't fit, and put the wrapped number
  beside it. In a chain of steps, a program can forget to look at a sign. A size that no allocation
  gives can't be forgotten, so these two functions give a number.

## Requirements

You need a C compiler, such as `gcc` or `clang`.

The build also needs this one, which is only a header. `.github/build.sh` fetches it. A program that
uses liballocator doesn't need it:

| Library | Version | What it does here |
|---|---|---|
| [libnum](https://github.com/adrian-tech-enthusiast/libnum#installation) | [2.2.0](https://github.com/adrian-tech-enthusiast/libnum/releases/tag/v2.2.0) or later | has small functions for numbers |

Only the tests need [libtest](https://github.com/adrian-tech-enthusiast/libtest) and
[libprng](https://github.com/adrian-tech-enthusiast/libprng), and `.github/build.sh` fetches them.
A test program that includes `allocator_counter_groups.h` needs libtest 4 or later too.

## Installation

The newest version is on the [releases
page](https://github.com/adrian-tech-enthusiast/liballocator/releases). These commands install
version 4.2.2:

1. Download the library and its headers:

   ```bash
   VERSION=v4.2.2
   sudo curl -fL https://github.com/adrian-tech-enthusiast/liballocator/releases/download/$VERSION/liballocator.so.4 -o /usr/local/lib/liballocator.so.4
   sudo ln -sf liballocator.so.4 /usr/local/lib/liballocator.so
   for header in allocator allocator_status_codes allocator_type allocator_size allocator_overlap allocator_list allocator_list_type allocator_arrays allocator_arena allocator_pool allocator_float allocator_analyzer allocator_analyzer_functions; do
     sudo curl -fL https://raw.githubusercontent.com/adrian-tech-enthusiast/liballocator/$VERSION/include/$header.h -o /usr/local/include/$header.h
   done
   ```

2. For your tests, download the second library too:

   ```bash
   sudo curl -fL https://github.com/adrian-tech-enthusiast/liballocator/releases/download/$VERSION/liballocator_test.so.4 -o /usr/local/lib/liballocator_test.so.4
   sudo ln -sf liballocator_test.so.4 /usr/local/lib/liballocator_test.so
   for header in allocator_block_table allocator_job allocator_counter allocator_counter_failures allocator_counter_groups allocator_counter_limits allocator_strict allocator_stress; do
     sudo curl -fL https://raw.githubusercontent.com/adrian-tech-enthusiast/liballocator/$VERSION/include/$header.h -o /usr/local/include/$header.h
   done
   ```

3. Tell the system where it is. The second command prints the path when it is found:

   ```bash
   sudo ldconfig
   ldconfig -p | grep liballocator.so
   ```

To put the library into your program instead, link `liballocator.a` from the same release, and
`liballocator_test.a` before it into a test. To build
the library yourself, clone the repository, run `.github/build.sh`, and then
`sudo .github/build.sh install`, which writes to `/usr/local`, or to the folder in `PREFIX`.

## Usage

### Example: a list that grows

```c
#include <stdio.h>
#include <stdlib.h>
#include <allocator.h>

int main(void) {
  // Room for 3 numbers.
  int *squares = allocator_allocate_int(3);
  if (squares == NULL) {
    fprintf(stderr, "Error: there is no memory left.\n");
    return EXIT_FAILURE;
  }

  // Room for 6. The old block stays valid until there is a new one.
  int *more_squares = allocator_resize(squares, 6, sizeof(int));
  if (more_squares == NULL) {
    fprintf(stderr, "Error: there is no memory left.\n");
    allocator_free(squares);
    return EXIT_FAILURE;
  }

  for (int i = 0; i < 6; i++) {
    more_squares[i] = i * i;
  }
  printf("The last square is %d.\n", more_squares[5]);
  allocator_free(more_squares);
  return EXIT_SUCCESS;
}
```

It prints:

```text
The last square is 25.
```

- **An array of one type takes no `sizeof`:** `allocator_allocate_double()`, `_size_t()`, `_int()`
  and `_char()` know the size of a value. `allocator_allocate_float()` stands in
  `allocator_float.h`. With `double *x = allocator_allocate(n, sizeof(float))`, the block would be
  too short, and no compiler says so.
- **A table takes its rows and its columns:** `allocator_allocate_double_table(rows, columns)`, and
  `allocator_allocate_size_t_table()`. A product that doesn't fit is refused. The value of a row and
  a column stands at `table[row * columns + column]`.
- **A text takes its length:** `allocator_allocate_text(length)` has one byte more, and sets it to
  0.
- **Everything else,** such as structs, takes `allocator_allocate()` with the size of one item.
- **A new block holds bytes that nobody set,** as with `malloc()`. Give each value its start in a
  loop, or take the same function with `_zeroed` in its name, such as
  `allocator_allocate_zeroed_double()`, when 0 is the value that you want.

### A size with several parts

`allocator_allocate()` checks the product of its two numbers. When one of them is a result itself,
such as threads times rows, work it out with `allocator_size.h`. A step that doesn't fit gives
`SIZE_MAX`, and so does every sum or product after it. No block has this size, so one look at the
end is enough:

```c
#include <stdio.h>
#include <stdlib.h>
#include <allocator.h>
#include <allocator_size.h>

// A header of 16 bytes, and behind it a table of numbers for each thread.
static unsigned char* create_tables(size_t threads, size_t rows, size_t columns) {
  size_t cells = allocator_size_multiply(rows, columns);
  size_t all_cells = allocator_size_multiply(cells, threads);
  size_t table_bytes = allocator_size_multiply(all_cells, sizeof(double));
  size_t bytes = allocator_size_add(table_bytes, 16);
  return allocator_allocate(bytes, 1);
}

int main(void) {
  unsigned char *tables = create_tables(4, 1000, 50);
  const char *answer = (tables == NULL) ? "no block" : "a block";
  printf("4 threads: %s.\n", answer);
  allocator_free(tables);

  // So many threads would make the size go round to 16 bytes.
  unsigned char *too_many = create_tables((size_t)-1 / 8 + 1, 1000, 50);
  answer = (too_many == NULL) ? "no block" : "a block";
  printf("Too many threads: %s.\n", answer);
  allocator_free(too_many);
  return EXIT_SUCCESS;
}
```

It prints:

```text
4 threads: a block.
Too many threads: no block.
```

- **For a message of your own,** compare the result with `SIZE_MAX` from `<stdint.h>`.
- **`allocator_size.h` and `allocator_overlap.h` work alone.** A library that only checks sizes or
  overlaps includes them, and doesn't link this one.
- **A 0 is no mistake here:** its product is 0, also with a number that didn't fit, because a table
  without a row needs no byte. `allocator_allocate()` refuses a block of 0 bytes.
- **Don't subtract from a result, or divide it,** before the block is there. It would no longer be
  `SIZE_MAX`.

### A count that went below 0

A program works out a count, such as the rows without the headers. When there are more headers than
rows, the result goes below 0, and as a `size_t` it is a number near `SIZE_MAX`. A function that
gets this count reads behind its array until the system ends the program.
`allocator_is_possible()` finds it, because no array can have so many items:

```c
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <allocator_size.h>

// Add the numbers of an array.
static bool can_add(const double *values, size_t count, double *sum_out) {
  if (values == NULL || !allocator_is_possible(count, sizeof(*values))) {
    return false;
  }
  double sum = 0.0;
  for (size_t i = 0; i < count; i++) {
    sum += values[i];
  }
  *sum_out = sum;
  return true;
}

int main(void) {
  const double values[] = {1.5, 2.25, 4.0};
  size_t row_count = 3;
  size_t header_counts[] = {1, 4};
  for (size_t i = 0; i < 2; i++) {
    double sum = 0.0;
    bool is_added = can_add(values, row_count - header_counts[i], &sum);
    const char *answer = is_added ? "added" : "refused";
    printf("%zu headers: %s, %g.\n", header_counts[i], answer, sum);
  }
  return EXIT_SUCCESS;
}
```

It prints:

```text
1 headers: added, 3.75.
4 headers: refused, 0.
```

- **The limit is `PTRDIFF_MAX` bytes,** as for `malloc()`. The function divides, so nothing goes
  round.
- **It can't find a count that is only a little too large.** Nobody can see how long an array is.

### A list that grows

When nobody knows how many items will come, `struct allocator_list` takes one after the other. It
doubles its room each time it is full, so many items cost few new blocks:

```c
#include <stdio.h>
#include <stdlib.h>
#include <allocator.h>

int main(void) {
  struct allocator_list squares;
  allocator_list_start(&squares, sizeof(int));
  for (int i = 0; i < 100; i++) {
    int *place = allocator_list_add(&squares);
    if (place == NULL) {
      fprintf(stderr, "Error: there is no memory for the next square.\n");
      allocator_list_free(&squares);
      return EXIT_FAILURE;
    }
    *place = i * i;
  }
  const int *numbers = squares.items;
  printf("%zu numbers, the last one is %d.\n", squares.count, numbers[99]);
  allocator_list_free(&squares);
  return EXIT_SUCCESS;
}
```

It prints:

```text
100 numbers, the last one is 9801.
```

- **`allocator_list_add()` gives the place of the new item,** and the program writes it there. Don't
  keep the address: the next call can move all items.
- **`allocator_list_add_many()` adds several items with one call,** and gives the place of the first
  one. It is for items that are there already, such as the bytes of a text.
- **Without memory, both give `NULL`,** and the list is as it was. Its items are still there, and it
  still has to be freed.
- **`allocator_list_remove()` takes one item out,** and the items behind it move up by one place.
- **`allocator_list_clear()` takes all items out.** Both keep the memory for the next ones.

### An object with several arrays

A struct with several arrays names each one twice, where it is made and where it is freed. An array
that is forgotten in one of the two is lost, or used without an address. With a list, each array
stands in one place:

```c
#include <stdio.h>
#include <stdlib.h>
#include <allocator.h>

#define ARRAY_COUNT 3

struct network {
  size_t rows;
  size_t columns;
  double *weights;
  double *bias;
  size_t *order;
};

// The one place that knows the arrays.
static void list_arrays(struct network *network, struct allocator_array *arrays_out) {
  size_t cells = allocator_size_multiply(network->rows, network->columns);
  arrays_out[0] = (struct allocator_array){.doubles = &network->weights, .count = cells};
  arrays_out[1] = (struct allocator_array){.doubles = &network->bias, .count = network->rows};
  arrays_out[2] = (struct allocator_array){.sizes = &network->order, .count = network->rows};
}

int main(void) {
  struct network network = {.rows = 2, .columns = 3};
  struct allocator_array arrays[ARRAY_COUNT];
  list_arrays(&network, arrays);
  enum allocator_status status = allocator_create_arrays(arrays, ARRAY_COUNT);
  if (status != ALLOCATOR_OK) {
    const char *text = allocator_status_text(status);
    fprintf(stderr, "Error: %s\n", text);
    return EXIT_FAILURE;
  }
  network.weights[5] = 0.5;
  printf("%.1f and %.1f, %zu\n", network.weights[0], network.weights[5], network.order[1]);
  allocator_free_arrays(arrays, ARRAY_COUNT);
  return EXIT_SUCCESS;
}
```

It prints:

```text
0.0 and 0.5, 0
```

- **All arrays are there, or none.** After a failure, each field is `NULL`, so the function that
  destroys the object can be called in any case.
- **The sizes are looked at first,** before the first block. A list with a mistake is refused, such
  as the same field in two entries.
- **Every value is 0** at the start.

### A function that writes into arrays of its caller

This function writes its sums and its differences into two arrays that the caller gives. When the
sums take the place of `a`, the values of `a` are gone before the differences need them. Nobody
would see it: the results are wrong, and no memory is broken. So the function names its arrays in
a list, and asks once:

```c
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <allocator.h>

/**
 * Add and subtract two arrays.
 *
 * @param const double *a
 *   The first array.
 * @param const double *b
 *   The second one.
 * @param double *sums_out
 *   Receives the sums. It can't share memory with another array.
 * @param double *differences_out
 *   Receives the differences. It can't share memory with another array either.
 * @param size_t count
 *   The number of values of each array.
 *
 * @return bool
 *   True when it is done. False when a result would be written over another array.
 */
static bool add_and_subtract(const double *a, const double *b, double *sums_out, double *differences_out, size_t count) {
  const struct allocator_block blocks[] = {
    allocator_read_doubles(a, count),
    allocator_read_doubles(b, count),
    allocator_written_doubles(sums_out, count),
    allocator_written_doubles(differences_out, count),
  };
  if (!allocator_are_apart(blocks, 4)) {
    return false;
  }
  for (size_t i = 0; i < count; i++) {
    sums_out[i] = a[i] + b[i];
    differences_out[i] = a[i] - b[i];
  }
  return true;
}

int main(void) {
  double a[] = {10.0, 20.0, 30.0};
  const double b[] = {1.0, 2.0, 3.0};
  double sums[3];
  double differences[3];
  if (!add_and_subtract(a, b, sums, differences, 3)) {
    fprintf(stderr, "Error: the arrays share memory.\n");
    return EXIT_FAILURE;
  }
  printf("sums: %g %g %g\n", sums[0], sums[1], sums[2]);
  printf("differences: %g %g %g\n", differences[0], differences[1], differences[2]);

  // The sums can't go into a.
  if (add_and_subtract(a, b, a, differences, 3)) {
    fprintf(stderr, "Error: add_and_subtract() did not refuse arrays that share memory.\n");
    return EXIT_FAILURE;
  }
  printf("refused: a is still %g %g %g\n", a[0], a[1], a[2]);
  return EXIT_SUCCESS;
}
```

It prints:

```text
sums: 11 22 33
differences: 9 18 27
refused: a is still 10 20 30
```

- **Two arrays that are only read may be the same one:** `add_and_subtract(a, a, sums, differences,
  3)` works.
- **The two functions take the number of values, and not of bytes.** For an array of another type,
  the program fills the `struct allocator_block` itself, with its bytes.

### Your own allocator

Without a word from you, the blocks come from `malloc()`. A program that wants something else fills
a `struct allocator`, and sets it at its start. This one shows each call:

```c
#include <stdio.h>
#include <stdlib.h>
#include <allocator.h>

static void* show_allocate(size_t size, void *context) {
  FILE *stream = context;
  fprintf(stream, "allocate %zu bytes\n", size);
  return malloc(size);
}

static void* show_resize(void *block, size_t size, void *context) {
  FILE *stream = context;
  fprintf(stream, "resize to %zu bytes\n", size);
  return realloc(block, size);
}

static void show_free(void *block, void *context) {
  FILE *stream = context;
  fprintf(stream, "free\n");
  free(block);
}

int main(void) {
  // Each function gets the context.
  struct allocator shown = {
    .allocate = show_allocate,
    .resize = show_resize,
    .release = show_free,
    .context = stdout,
  };
  enum allocator_status status = allocator_set(&shown);
  if (status != ALLOCATOR_OK) {
    const char *reason = allocator_status_text(status);
    fprintf(stderr, "Error: %s\n", reason);
    return EXIT_FAILURE;
  }

  double *prices = allocator_allocate_double(4);
  if (prices == NULL) {
    fprintf(stderr, "Error: there is no memory left.\n");
    return EXIT_FAILURE;
  }
  allocator_free(prices);
  return EXIT_SUCCESS;
}
```

It prints:

```text
allocate 32 bytes
free
```

- **Set it once, before the first block and the first thread.** After the first request for a block
  it is refused, because that block would go back to the wrong allocator. The status is
  `ALLOCATOR_TOO_LATE` then, and the call has to move to the start of the program.
- **Your functions** give blocks that are aligned like those of `malloc()`, are safe with threads
  when your program has several, and never call this library. They never see a size of 0, or `NULL`
  for a block.
- **Don't load a second copy of the library while the program runs,** as `dlopen()` does with a
  plugin that has it inside. There would be two allocators, and a block could go back to the wrong
  one.

### A test for "no memory left"

`malloc()` almost never fails, so what a program does then is rarely tested. With the counter, a
test makes each request fail in turn, and sees whether the program notices it and leaves no block.
The counter stands in the second library, so link the test with `-lallocator_test -lallocator`:

```c
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <allocator.h>
#include <allocator_counter.h>

// The function to test: it needs two blocks, and gives false when there is no memory.
static bool use_two_blocks(void) {
  int *first = allocator_allocate_int(10);
  if (first == NULL) {
    return false;
  }
  int *second = allocator_allocate_int(10);
  if (second == NULL) {
    allocator_free(first);
    return false;
  }
  allocator_free(first);
  allocator_free(second);
  return true;
}

// The job of the test: it calls the function, and says how that ended.
static enum allocator_job_result try_two_blocks(void *context) {
  (void)context;
  bool is_done = use_two_blocks();
  return is_done ? ALLOCATOR_JOB_DONE : ALLOCATOR_JOB_FAILED;
}

int main(void) {
  // From here on, each block goes through the counter. It comes from malloc().
  struct allocator_counter *counter = allocator_counter_of_program();
  enum allocator_status status = allocator_counter_install(counter);
  if (status != ALLOCATOR_OK) {
    const char *reason = allocator_status_text(status);
    fprintf(stderr, "Error: %s\n", reason);
    return EXIT_FAILURE;
  }

  // The function has to ask twice. One request fails in each round, and none in the last one:
  // first each request alone, and then each one with all after it.
  const struct allocator_counter_job job = {.run = try_two_blocks, .request_count = 2};
  struct allocator_counter_result result = allocator_counter_fail_both_ways(counter, &job);
  printf("%s\n", result.text);
  return result.is_right ? EXIT_SUCCESS : EXIT_FAILURE;
}
```

It prints:

```text
requests for memory that fail, alone and with all after them: 2
```

- **A round is wrong** when a request failed and the job doesn't say so, when none failed and the
  job isn't done, or when a block is left. It is wrong too when fewer blocks are in use than before
  the run: the job freed one twice.
- **When something is wrong, the text says it for both ways:** `requests for memory that fail alone:
  2; wrong rounds: 1, the first is round 2. With all after them: 2`. In round 2, the second request
  fails.
- **Each way finds another mistake.** A job that goes on after a failure is wrong when one request
  fails alone. One that asks for memory again while it cleans up is wrong when all later requests
  fail too.
- **A number that changes with other libraries** can stay out: with a `request_count` of 0, the
  first way finds the number, and the second one has to come to the same. `most_rounds` is the limit
  then.
- **A test with work between the two ways,** such as emptying a log, calls
  `allocator_counter_fail_each()` and `allocator_counter_fail_from_each()` itself, and
  `allocator_counter_describe()` for the text. They stand in `allocator_counter_failures.h`, with
  all that only special cases need.
- **A job that asks for nothing is wrong too:** its memory comes from elsewhere, and nothing was
  tested.
- **In a program with several files,** each of them finds the same counter with
  `allocator_counter_of_program()`.
- **With [libtest](https://github.com/adrian-tech-enthusiast/libtest),** the `main()` of a test
  program is one call of `allocator_counter_run_groups()`. It installs the counter, runs the groups
  of tests, and finds the one that leaves a block.
- **The job can look at more,** such as the message of the program or its files. It gives
  `ALLOCATOR_JOB_WRONG` when something isn't right.
- **It always ends,** also when the job never succeeds, or asks for more memory each time.
- **To let one request fail alone,** there is `allocator_counter_fail_once()`.
  `allocator_counter_fail_from()` makes all later ones fail too, and `allocator_counter_fail_none()`
  ends both.

### How much memory does a program need at most?

Install the counter with `allocator_counter_install_measuring()`, and run the largest job that you
plan for. `allocator_counter_peak()` then gives the most bytes that were in use at the same time.
With that number as the limit, the same job works, and a larger one is refused cleanly:

```c
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <allocator.h>
#include <allocator_counter_limits.h>

// The job: a text grows, and a copy of its first half is made beside it. False without memory.
static bool copy_half(size_t length) {
  char *text = allocator_allocate_char(length / 2);
  if (text == NULL) {
    return false;
  }
  char *longer_text = allocator_resize(text, length, 1);
  if (longer_text == NULL) {
    allocator_free(text);
    return false;
  }
  char *copy = allocator_allocate_char(length / 2);
  if (copy == NULL) {
    allocator_free(longer_text);
    return false;
  }
  allocator_free(copy);
  allocator_free(longer_text);
  return true;
}

int main(void) {
  struct allocator_counter counter;
  enum allocator_status status = allocator_counter_install_measuring(&counter);
  if (status != ALLOCATOR_OK) {
    const char *reason = allocator_status_text(status);
    fprintf(stderr, "Error: %s\n", reason);
    return EXIT_FAILURE;
  }

  // The largest job that is planned for.
  if (!copy_half(1000)) {
    fprintf(stderr, "Error: there is no memory for the text.\n");
    return EXIT_FAILURE;
  }
  size_t peak = allocator_counter_peak(&counter);
  printf("It needs %zu bytes at most.\n", peak);

  status = allocator_counter_limit_total(&counter, peak);
  if (status != ALLOCATOR_OK) {
    const char *reason = allocator_status_text(status);
    fprintf(stderr, "Error: %s\n", reason);
    return EXIT_FAILURE;
  }
  const char *same = copy_half(1000) ? "works" : "fails";
  const char *larger = copy_half(1002) ? "works" : "fails";
  printf("With that limit, the same job %s, and a larger one %s.\n", same, larger);
  size_t bytes = allocator_counter_bytes(&counter);
  printf("%zu bytes are left.\n", bytes);
  return EXIT_SUCCESS;
}
```

It prints:

```text
It needs 1500 bytes at most.
With that limit, the same job works, and a larger one fails.
0 bytes are left.
```

- **For the finished program too:** a server with a limit refuses one request, and goes on with the
  others. Without one, the system may end the whole process when no memory is left.
- **The peak counts what the program asks for.** `malloc()` needs some more: a few bytes for each
  block, and the old block beside the new one while it moves a block to its new size. For an array
  of a fixed size, `allocator_arena_needed_size()` gives the number with all of that.
- **Memory in small pieces:** after a long time, a device can have enough free memory in total, but
  no large piece. `allocator_counter_limit_block()` brings that up in a test. It refuses each block
  above a size, and gives the smaller ones.
- **`ALLOCATOR_NO_LIMIT` takes a limit away.** A limit of 0 is refused: it reads like "none", and
  would refuse everything.
- **It costs time:** the counter keeps the size of each block in a table.
  `allocator_counter_start()` starts it without one, and then it knows no bytes.
- **It costs more with several threads,** with a table or without: all threads change the same
  counts. When two of them allocate many small blocks at the same time, they can take longer than
  one alone. A program that allocates once for each task, and not for each item, doesn't notice it.

### A program that asks for no memory after its start

A device that runs for years often takes all its memory at the start, so that it can't run out
later. Two lines after the start prove that a program does:

```c
size_t calls_at_start = allocator_counter_calls(&counter);
allocator_counter_fail_from(&counter, 1);
```

From here on every request fails, and each one is counted. At the end, `allocator_counter_calls()`
has to give the same number as `calls_at_start`.

### A test that finds hidden mistakes

`malloc()` is kind. A block that grows often stays where it is, a freed one often keeps its bytes,
and a new one is often full of zeros. So a mistake with memory can work for years, and fail on
another machine. The strict allocator is as unkind as the C standard allows:

```c
#include <stdio.h>
#include <stdlib.h>
#include <allocator.h>
#include <allocator_strict.h>

static void show_mistake(const struct allocator_finding *finding, void *context) {
  FILE *stream = context;
  const char *what;
  if (finding->mistake == ALLOCATOR_WRITTEN_BEHIND) {
    what = "written behind its end";
  } else if (finding->mistake == ALLOCATOR_BLOCK_LEFT) {
    what = "never freed";
  } else {
    what = "another mistake";
  }
  fprintf(stream, "The block of request %zu, ", finding->request_number);
  fprintf(stream, "%zu bytes: %s.\n", finding->size, what);
}

// The function to test. The first loop goes one step too far, and the names are never freed.
static void use_two_blocks(void) {
  int *numbers = allocator_allocate_int(4);
  char **names = allocator_allocate(2, sizeof(char *));
  if (numbers != NULL) {
    for (int i = 0; i <= 4; i++) {
      numbers[i] = i;
    }
  }
  if (names != NULL) {
    names[0] = "Ada";
  }
  allocator_free(numbers);
}

int main(void) {
  // The blocks come from malloc(). A million bytes of freed blocks are kept back.
  static struct allocator_strict strict;
  enum allocator_status status = allocator_strict_install(&strict, 1000000);
  if (status != ALLOCATOR_OK) {
    const char *reason = allocator_status_text(status);
    fprintf(stderr, "Error: %s\n", reason);
    return EXIT_FAILURE;
  }
  allocator_strict_set_report(&strict, show_mistake, stdout);
  use_two_blocks();
  size_t mistake_count = allocator_strict_finish(&strict);
  printf("Mistakes: %zu.\n", mistake_count);
  return EXIT_SUCCESS;
}
```

It prints, on a 64-bit PC:

```text
The block of request 1, 16 bytes: written behind its end.
The block of request 2, 16 bytes: never freed.
Mistakes: 2.
```

The number of a request is the same in every run of a program with one thread, so a debugger can
stop there. This is how each mistake shows:

| The mistake | What the strict allocator does | How it shows |
|---|---|---|
| a pointer from before a new size | each new size moves the block, also a smaller one | a read gives a wrong value, a write is told |
| a value that was never set | a new block is filled with `0x7FFA5A5A` | the value is no number as a `float` or a `double`, and 2,147,113,562 as an `int` |
| a freed block that is read | its bytes are overwritten with `0x7FFDDDDD`, and it is kept back for a while | a wrong value |
| a freed block that is written | its bytes are checked before it goes back, and at the end | it is told |
| a write before or behind a block | a guard stands on both sides, 32 bytes each on a PC | it is told, at the next new size, at the free or at the end |
| a block that is freed twice | while it is kept back, the table has it marked as freed; later it isn't there any more | it is told, and nothing is freed; another size gives `NULL` |
| an address that never was a block | it isn't in the table of blocks | it is told, and nothing is freed; another size gives `NULL` |
| a block that is left | the table still has it at the end | it is told |

- **"A wrong value"** means that your test has to notice. The allocator can't see who reads.
- **To find the place of a write,** call `allocator_strict_check()` between two steps of your
  program. It looks at every block, and tells what it finds.
- **Only AddressSanitizer and Valgrind find** a byte that is read behind a block, and a write that
  goes over the guard into another block. They also name the line of the program. The strict
  allocator hides other things from them, such as an unset value. So run your tests with it, and
  also without it under these tools.
- **It works where they don't exist,** such as on a small device with an arena as its source.

### Every way that memory can fail

A test that makes one request fail at a time finds most mistakes, but not the rare ones. In this
job, a block is lost only when a second request fails after the first failure, the one for a message
about it. `allocator_stress_run()` tries what can happen, and names the round that shows the
mistake:

```c
#include <stdio.h>
#include <stdlib.h>
#include <allocator.h>
#include <allocator_stress.h>

// The job says whether it did its work, or noticed that there was no memory.
static enum allocator_job_result join_texts(void *context) {
  (void)context;
  char *text = allocator_allocate_char(10);
  if (text == NULL) {
    return ALLOCATOR_JOB_FAILED;
  }
  char *copy = allocator_allocate_char(100);
  if (copy == NULL) {
    char *message = allocator_allocate_char(20);
    if (message == NULL) {
      return ALLOCATOR_JOB_FAILED; // The mistake: nobody frees the text.
    }
    allocator_free(message);
    allocator_free(text);
    return ALLOCATOR_JOB_FAILED;
  }
  allocator_free(copy);
  allocator_free(text);
  return ALLOCATOR_JOB_DONE;
}

int main(void) {
  struct allocator_stress stress;
  enum allocator_status status = allocator_stress_install(&stress);
  if (status != ALLOCATOR_OK) {
    const char *reason = allocator_status_text(status);
    fprintf(stderr, "Error: %s\n", reason);
    return EXIT_FAILURE;
  }

  // At most 1000 rounds of each kind.
  struct allocator_stress_report report = allocator_stress_run(&stress, 1000, join_texts, NULL);
  if (report.problem == ALLOCATOR_STRESS_BLOCK_LEFT) {
    struct allocator_finding block = report.finding;
    printf("A block is left: %zu bytes from request %zu.\n", block.size, block.request_number);
  }
  if (report.round.kind == ALLOCATOR_ROUND_ONE_AND_ALL) {
    printf("It happens when request %zu fails, and all after it.\n", report.round.first);
  }

  // The same round alone, for a debugger.
  report = allocator_stress_repeat(&stress, &report.round, join_texts, NULL);
  printf("That round alone shows %zu problem.\n", report.problem_count);
  return EXIT_SUCCESS;
}
```

It prints:

```text
A block is left: 10 bytes from request 1.
It happens when request 2 fails, and all after it.
That round alone shows 1 problem.
```

These are the rounds. Each of them runs without and with the strict allocator:

| What fails | How many rounds |
|---|---|
| nothing | 1 |
| one request | one for each request of the job |
| one request, and all after it | one for each request |
| two requests | one for each pair that can happen |
| each request with a chance of 1 in 2, 4, 8 and so on | 100 |
| what takes the bytes in use above a limit | one for each new peak of the job, one byte below it |
| a block above a size | one for each size that the job asks for, one byte below it |

- **The job** compares its result with the right one, and gives `ALLOCATOR_JOB_WRONG` when they
  differ. It does the same in each call, on one thread.
- **After each round** no block may be left, and no mistake with memory may have happened. A job
  that says "failed" although it got all its memory is told too.
- **`done_count`** says in how many rounds the job did its work although a request failed. Some jobs
  have a second way without that memory. For one that has none, a number above 0 means that it hides
  a failure.
- **`problem_count`** is 0 only when rounds were played and nothing is wrong. A run that couldn't
  start, or whose job never asked for memory, counts as one problem, `ALLOCATOR_STRESS_NOT_RUN`.
- **The random rounds** are the same in each run. `allocator_stress_set_seed()` gives other ones.
- **How long it takes** is up to you: a kind with more rounds than you allow is tested evenly, from
  its first round to its last one, and `left_out_count` says how many are missing at least.

### A device without `malloc()`

Compile the library with `ALLOCATOR_WITHOUT_MALLOC`. Then it calls no memory function of C, and
gives no block until your program has set its own allocator. The build needs the header of libnum,
which stands beside this library here:

```bash
git clone --depth 1 --branch v1.10.0 https://github.com/adrian-tech-enthusiast/libnum.git ../libnum
gcc -std=c11 -O2 -DALLOCATOR_WITHOUT_MALLOC -Iinclude -I../libnum/include -c src/*.c
ar rcs liballocator.a *.o
```

The arena is an allocator for this. It hands out pieces of one array, and says how large the array
has to be:

```c
#include <stdio.h>
#include <stdlib.h>
#include <allocator.h>
#include <allocator_arena.h>

int main(void) {
  // They have to stay as long as the program uses memory.
  static unsigned char memory[4096];
  static struct allocator_arena arena;
  enum allocator_status status = allocator_arena_install(&arena, memory, sizeof(memory));
  if (status != ALLOCATOR_OK) {
    const char *reason = allocator_status_text(status);
    fprintf(stderr, "Error: %s\n", reason);
    return EXIT_FAILURE;
  }

  int *numbers = allocator_allocate_int(10);
  if (numbers == NULL) {
    fprintf(stderr, "Error: the array is full.\n");
    return EXIT_FAILURE;
  }
  allocator_free(numbers);
  size_t needed_size = allocator_arena_needed_size(&arena);
  printf("An array of %zu bytes is enough.\n", needed_size);
  return EXIT_SUCCESS;
}
```

It prints, on a 64-bit PC:

```text
An array of 79 bytes is enough.
```

- **Each block costs a little more** than its own bytes: 16 before it, and up to 15 so that the next
  one is aligned. The number above also has 15 for an array that starts at any address.
- **It is for few blocks:** each call goes through them from the start of the array.
- **It hides mistakes** from AddressSanitizer and Valgrind, which see one array. Test your program
  without it, too.
- **It is for one thread at a time,** and never waits for another. A program with several threads
  puts its own lock around it, in three functions of its own. This is the first one; the other two
  do the same around `resize` and `release`. Without the lock, the third one leaves the block alone:
  a lost block is better than two threads in the arena at once.

```c
struct locked_arena {
  struct allocator arena; // What allocator_arena_functions() gave.
  mtx_t lock; // From <threads.h>. Use the lock of your system.
};

static void* allocate_locked(size_t size, void *context) {
  struct locked_arena *locked = context;
  if (mtx_lock(&locked->lock) != thrd_success) {
    return NULL;
  }
  void *block = locked->arena.allocate(size, locked->arena.context);
  (void)mtx_unlock(&locked->lock);
  return block;
}
```

### Blocks of the same size, in the same few steps

The arena goes through its blocks, so its time grows with their number. A pool has blocks of one
size, and each call takes the same few steps, without a loop. A program with a few sizes puts pools
behind each other:

```c
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <allocator.h>
#include <allocator_pool.h>

int main(void) {
  // 100 blocks of 32 bytes, and 10 of 512. They have to stay as long as the program uses memory.
  static _Alignas(max_align_t) unsigned char small_memory[100 * 32];
  static _Alignas(max_align_t) unsigned char large_memory[10 * 512];
  static struct allocator_pool small_pool;
  static struct allocator_pool large_pool;
  enum allocator_status status = allocator_pool_install(&small_pool, 32, small_memory, sizeof(small_memory));
  if (status != ALLOCATOR_OK) {
    const char *reason = allocator_status_text(status);
    fprintf(stderr, "Error: %s\n", reason);
    return EXIT_FAILURE;
  }

  // The small pool hands on what is too large for it. The large one is only started: the program
  // asks the small one.
  status = allocator_pool_start(&large_pool, 512, large_memory, sizeof(large_memory));
  if (status != ALLOCATOR_OK) {
    const char *reason = allocator_status_text(status);
    fprintf(stderr, "Error: %s\n", reason);
    return EXIT_FAILURE;
  }
  struct allocator large_blocks = allocator_pool_functions(&large_pool);
  status = allocator_pool_set_larger(&small_pool, &large_blocks);
  if (status != ALLOCATOR_OK) {
    const char *reason = allocator_status_text(status);
    fprintf(stderr, "Error: %s\n", reason);
    return EXIT_FAILURE;
  }

  int *numbers = allocator_allocate_int(8);
  char *line = allocator_allocate_char(200);
  if (numbers == NULL || line == NULL) {
    fprintf(stderr, "Error: a pool is empty.\n");
    allocator_free(numbers);
    allocator_free(line);
    return EXIT_FAILURE;
  }
  allocator_free(numbers);
  allocator_free(line);
  size_t small_count = allocator_pool_needed_blocks(&small_pool);
  size_t large_count = allocator_pool_needed_blocks(&large_pool);
  printf("Small blocks: %zu of 100.\n", small_count);
  printf("Large blocks: %zu of 10.\n", large_count);
  return EXIT_SUCCESS;
}
```

It prints:

```text
Small blocks: 1 of 100.
Large blocks: 1 of 10.
```

- **An empty pool gives nothing,** also when the next one has blocks left. So you can plan each pool
  alone, and `allocator_pool_needed_blocks()` tells how many blocks it needs. When that is the
  number of all its blocks, the pool may have been too small.
- **A block that grows** stays where it is as long as it fits, and then moves to the next pool. One
  that shrinks never moves.
- **The row has an end:** `allocator_pool_set_larger()` refuses a pool that hands its large requests
  back to this one.
- **As the arena, it is for one thread at a time,** and it hides mistakes. It can't see a block that
  is freed twice: test your program with the strict allocator in front of the pool. That one keeps a
  table that grows, so for the test the last pool needs a larger allocator behind it.

### An allocator in front of another one

The calls with `_install` put an allocator in front of `malloc()`, or into an array, and set it for
the program. For anything else, such as a test on a device without `malloc()`, start each part with
its `_start()`, and hand its functions to the next one:

```c
#include <stdio.h>
#include <stdlib.h>
#include <allocator.h>
#include <allocator_arena.h>
#include <allocator_strict.h>

int main(void) {
  static unsigned char memory[20000];
  static struct allocator_arena arena;
  static struct allocator_strict strict;
  enum allocator_status status = allocator_arena_start(&arena, memory, sizeof(memory));
  if (status != ALLOCATOR_OK) {
    const char *reason = allocator_status_text(status);
    fprintf(stderr, "Error: %s\n", reason);
    return EXIT_FAILURE;
  }

  // The strict allocator takes its blocks from the arena.
  struct allocator pieces = allocator_arena_functions(&arena);
  status = allocator_strict_start(&strict, 1000, &pieces);
  if (status != ALLOCATOR_OK) {
    const char *reason = allocator_status_text(status);
    fprintf(stderr, "Error: %s\n", reason);
    return EXIT_FAILURE;
  }

  // Only the one in front is set.
  struct allocator front = allocator_strict_functions(&strict);
  status = allocator_set(&front);
  if (status != ALLOCATOR_OK) {
    const char *reason = allocator_status_text(status);
    fprintf(stderr, "Error: %s\n", reason);
    return EXIT_FAILURE;
  }
  int *numbers = allocator_allocate_int(4);
  if (numbers == NULL) {
    fprintf(stderr, "Error: there is no memory for the numbers.\n");
    return EXIT_FAILURE;
  }
  numbers[4] = 1; // The mistake: there are 4 numbers.
  allocator_free(numbers);
  size_t mistake_count = allocator_strict_finish(&strict);
  printf("Mistakes: %zu.\n", mistake_count);
  return EXIT_SUCCESS;
}
```

It prints:

```text
Mistakes: 1.
```

### `malloc()`, an arena or a pool?

| | `malloc()` | Arena | Pool |
|---|---|---|---|
| **Take it when** | the system has it, and nothing speaks against it | there is a fixed amount of memory, for few blocks of any size | each call has to take the same time, and you know the sizes |
| **Time of a call** | short, but nobody promises a limit | grows with the number of blocks | the same few steps, however many blocks |
| **Lost memory** | a little for each block | 16 bytes before each block, and the gaps between blocks | the rest of each block that the request doesn't fill |
| **It can fail although enough bytes are free** | rarely | yes, when they are in several places | yes, when the pool of that size is empty |
| **Several threads** | yes | with your own lock | with your own lock |
| **How full is it?** | the counter: `allocator_counter_peak()` | `allocator_arena_needed_size()`, `allocator_arena_free_bytes()`, `allocator_arena_largest_block()` | `allocator_pool_needed_blocks()` |

When `allocator_arena_free_bytes()` gives much more than `allocator_arena_largest_block()`, the free
bytes of the arena are in many places.

### gcc's static analyzer

`gcc -fanalyzer` knows `malloc()` and `free()` by their names, and says nothing about a leak behind
other functions. With `ALLOCATOR_FOR_ANALYZER`, `allocator.h` shows it what the functions for blocks
do. That is for this check only, because such a program goes around the library:

```bash
gcc -fanalyzer -Wsystem-headers -DALLOCATOR_FOR_ANALYZER -c my_program.c
```

Without `-Wsystem-headers`, gcc is silent about a leak on a path that ends in `return NULL;`: `NULL`
is a macro of a system header. With the library in `/usr/local`, a folder of the system for gcc, it
would miss a block that is freed twice too.

The shared checks of [c-library-ci](https://github.com/adrian-tech-enthusiast/c-library-ci), from
version 1.8.0 on, do the same for a library that names liballocator in `.github/deps.txt`: they put
`allocator_analyzer.h` in the place of `allocator.h`. They don't set `-Wsystem-headers`.

### Compiling

Save the example as `my_program.c`, and link it with the library:

```bash
gcc -o my_program my_program.c -lallocator
```

With `liballocator.a` in the same folder, the library becomes a part of your program:

```bash
gcc -o my_program my_program.c liballocator.a
```

A test that includes the header of the counter, of the strict or of the stress allocator needs the
second library too, which stands before the first one:

```bash
gcc -o my_program my_program.c -lallocator_test -lallocator
```

## API

Each function is described in its header:

| Header | What it has |
|---|---|
| [`allocator.h`](include/allocator.h) | the calls of a program. It includes the next six |
| [`allocator_status_codes.h`](include/allocator_status_codes.h) | `enum allocator_status`, which says why a call failed |
| [`allocator_type.h`](include/allocator_type.h) | `struct allocator`, and what `NULL` and `SIZE_MAX` mean everywhere |
| [`allocator_size.h`](include/allocator_size.h), [`allocator_overlap.h`](include/allocator_overlap.h) | sizes with several parts, arrays that can't exist, and blocks that share a byte |
| [`allocator_list.h`](include/allocator_list.h) | a list that grows with each item. Its struct stands in `allocator_list_type.h` |
| [`allocator_arrays.h`](include/allocator_arrays.h) | all arrays of an object, from one list |
| [`allocator_arena.h`](include/allocator_arena.h), [`allocator_pool.h`](include/allocator_pool.h) | the memory of a device without `malloc()` |
| [`allocator_float.h`](include/allocator_float.h) | arrays of `float` |
| [`allocator_analyzer.h`](include/allocator_analyzer.h) | takes the place of `allocator.h` for gcc's analyzer. The functions that it reads then stand in `allocator_analyzer_functions.h` |

These belong to `liballocator_test`:

| Header | What it has |
|---|---|
| [`allocator_counter.h`](include/allocator_counter.h) | the counter, with what most tests need |
| [`allocator_counter_failures.h`](include/allocator_counter_failures.h) | chosen calls that fail, for special cases |
| [`allocator_counter_limits.h`](include/allocator_counter_limits.h) | the bytes in use, their peak, and two limits |
| [`allocator_counter_groups.h`](include/allocator_counter_groups.h) | the `main()` of a test program, for libtest |
| [`allocator_strict.h`](include/allocator_strict.h), [`allocator_stress.h`](include/allocator_stress.h) | the strict and the stress allocator |
| [`allocator_job.h`](include/allocator_job.h) | the type of a job, for the counter and the stress allocator |

| Function | What it does |
|---|---|
| `allocator_set()` | sets your own allocator, a `struct allocator` |
| `allocator_status_text()` | gives the sentence for a status, for a message of the program |
| `allocator_allocate()` | gives a block for a number of items |
| `allocator_allocate_zeroed()` | does the same, with every byte 0 |
| `allocator_allocate_double()`, `allocator_allocate_size_t()`, `allocator_allocate_int()`, `allocator_allocate_char()` | give an array of one type |
| `allocator_allocate_zeroed_double()`, `allocator_allocate_zeroed_size_t()`, `allocator_allocate_zeroed_int()`, `allocator_allocate_zeroed_char()` | give the same, with every value 0 |
| `allocator_allocate_double_table()`, `allocator_allocate_size_t_table()` | give a table of rows and columns, in one block |
| `allocator_allocate_zeroed_double_table()`, `allocator_allocate_zeroed_size_t_table()` | give the same, with every value 0 |
| `allocator_allocate_text()` | gives room for a text of a length, and its closing zero byte |
| `allocator_allocate_float()`, `allocator_allocate_zeroed_float()` | the same for `float`, in `allocator_float.h` |
| `allocator_resize()` | gives a block another size, and keeps what it holds |
| `allocator_list_start()`, `allocator_list_add()` | start a list, and give the place for one more item |
| `allocator_list_add_many()` | gives the place for several items at once |
| `allocator_list_remove()` | takes one item out of a list |
| `allocator_list_clear()`, `allocator_list_free()` | take all items out of a list, and free its memory |
| `allocator_create_arrays()`, `allocator_free_arrays()` | make and free all arrays of an object from one list |
| `allocator_free()` | frees a block, and leaves `errno` as it was |
| `allocator_are_overlapping()` | tells whether two blocks share a byte |
| `allocator_are_apart()` | tells whether no block that a function writes shares a byte with another one of its blocks |
| `allocator_read_items()`, `allocator_written_items()` | describe an array of any type for `allocator_are_apart()` |
| `allocator_read_doubles()`, `allocator_written_doubles()` | the same for an array of `double` |
| `allocator_size_multiply()`, `allocator_size_add()` | work out a size with several parts, and give `SIZE_MAX` when it doesn't fit |
| `allocator_is_possible()` | tells whether an array of so many items can exist |
| `allocator_counter_install()` | starts a counter in front of `malloc()`, and sets it as the allocator of the program |
| `allocator_counter_of_program()` | gives the one counter of a program, the same in each of its files |
| `allocator_counter_start()` | starts a counter in front of another allocator |
| `allocator_counter_functions()` | gives the counter as an allocator |
| `allocator_counter_blocks()`, `allocator_counter_calls()` | give the blocks in use, and the calls that asked for memory |
| `allocator_counter_run_groups()` | installs the counter, runs the groups of a test program with libtest, and gives the exit code |
| `allocator_counter_blocks_for_groups()` | gives the blocks in use to libtest. A program calls `allocator_counter_run_groups()`, and not this one |
| `allocator_counter_fail_once()`, `allocator_counter_fail_from()` | make one later call fail, or that one and all after it |
| `allocator_counter_fail_none()` | makes no call fail any more |
| `allocator_counter_fail_each()` | runs a job again and again, and lets each of its requests fail in turn |
| `allocator_counter_fail_from_each()` | does the same, and lets every later request of the round fail too |
| `allocator_counter_describe()` | says whether the report of such a run is right, and puts it into words |
| `allocator_counter_fail_both_ways()` | runs a job in both ways, and gives one answer and one text for the line of a test |
| `allocator_counter_install_measuring()` | does what `allocator_counter_install()` does, with a counter that knows the size of each block |
| `allocator_counter_start_measuring()` | starts such a counter in front of another allocator |
| `allocator_counter_bytes()`, `allocator_counter_peak()` | give the bytes in use, and the most at any time |
| `allocator_counter_limit_total()` | sets how many bytes may be in use |
| `allocator_counter_limit_block()` | sets how large one block may be |
| `allocator_strict_install()` | starts a strict allocator in front of `malloc()`, and sets it as the allocator of the program |
| `allocator_strict_start()` | starts a strict allocator in front of another one |
| `allocator_strict_set_report()` | sets the function that is told each mistake |
| `allocator_strict_functions()` | gives the strict allocator as an allocator |
| `allocator_strict_check()` | looks at every block now, and gives the number of mistakes |
| `allocator_strict_finish()` | does the same at the end, and tells which blocks are left |
| `allocator_stress_install()` | starts a stress allocator in front of `malloc()`, and sets it as the allocator of the program |
| `allocator_stress_start()` | starts a stress allocator in front of another one |
| `allocator_stress_set_seed()` | sets where the random rounds start |
| `allocator_stress_functions()` | gives the stress allocator as an allocator |
| `allocator_stress_run()` | runs a job under every way that memory can fail |
| `allocator_stress_repeat()` | runs it in one round alone |
| `allocator_arena_install()` | starts an arena in an array, and sets it as the allocator of the program |
| `allocator_arena_start()` | only starts it, for an allocator in front of it |
| `allocator_arena_functions()` | gives the arena as an allocator |
| `allocator_arena_needed_size()` | tells how large the array has to be |
| `allocator_arena_free_bytes()`, `allocator_arena_largest_block()` | tell how many bytes are free, and how large one new block can be |
| `allocator_pool_install()` | starts a pool in an array, and sets it as the allocator of the program |
| `allocator_pool_start()` | only starts it, for an allocator in front of it |
| `allocator_pool_set_larger()` | sets the allocator for the requests that are too large for its blocks |
| `allocator_pool_functions()` | gives the pool as an allocator |
| `allocator_pool_capacity()`, `allocator_pool_needed_blocks()` | tell how many blocks a pool has, and how many it needs |

## How it is built

Every allocator is a `struct allocator`: three functions that allocate, resize and free, and a
context that they get. Most of them have another one behind them, the source, and hand each request
on to it. So a program can put them in front of each other, and `malloc()` stands at the end.

The files of `src/` make two libraries. `liballocator` has the calls of a program, its helpers, the
arena and the pool. `liballocator_test` has the other three, and calls the first one. The setting
`TEST_LIBRARY` in `.github/library.conf` lists its files:

| Part | Files in `src/` |
|---|---|
| **The calls of a program** | `allocator.c` checks each size, and asks the one allocator that the program has set. `allocator_list.c` is the list that grows, and `allocator_arrays.c` makes the arrays of an object |
| **Helpers for a caller** | `status_codes.c` has a sentence for each status. The functions for sizes and overlaps stand in their headers, so a program can use them without the library |
| **The counter** | `allocator_counter.c` counts the requests and refuses chosen ones, `allocator_counter_limits.c` measures the blocks and sets the limits, `allocator_counter_failures.c` chooses the requests that fail and runs a job once for each of them, `allocator_counter_ways.c` does that in both ways, and `allocator_counter_text.c` puts the reports into words |
| **The strict allocator** | `allocator_strict.c` takes the requests, `allocator_strict_marks.c` fills the blocks and looks at them, and `allocator_strict_kept_blocks.c` keeps the freed ones |
| **The stress allocator** | `allocator_stress.c` knows which rounds there are, `allocator_stress_round.c` plays one, `allocator_stress_requests.c` decides which request fails, and `allocator_stress_report.c` says what a round has shown |
| **An array of the program** | `allocator_arena.c` cuts blocks of any size out of it, and `allocator_pool.c` blocks of one size. They have no source. `alignment.c` finds the first place for a block |
| **What these three need** | `chosen_source.c` chooses the source, `block_table.c` knows every block with its size, and `number_list.c` keeps numbers |
| **What both libraries need** | three headers with a few lines each, which both compile: `default_allocator.h` is the allocator of a program that sets none, `malloc()`. `complete_allocator.h` says whether an allocator can be used, and `capacity.h` how an array grows |

A request goes this way in a test that has installed a counter:

1. `allocator_allocate()` multiplies the number of items by their size, and refuses a 0 and a
   product that is too large.
2. It asks the allocator that is set, which is the counter.
3. The counter counts the request. When this is the one that has to fail, it gives `NULL`.
4. Otherwise it asks its source, which is `malloc()`, and hands the block back.

The functions with `internal` in their names are for these files only. So is
`allocator_block_table.h`: no program calls anything in it. It is installed because the counter, the
strict and the stress allocator have such a table as a field, and a program that declares one of
them needs its size.

## Upgrading

[UPGRADING.md](UPGRADING.md) says what a program has to change for each new major version.

## Contributing

Bug reports and pull requests are welcome.

1. Fork the repository, and create a branch for your change.
2. Make the change with a test for it, and run `.github/build.sh`, which builds the library and runs
   the tests.
3. Open a pull request that says what you changed and why.

What you send in comes under Apache-2.0 too, as section 5 of the license says.

## License

[Apache License 2.0](LICENSE), from version 3.3.0 on. You may use, change and pass on the library,
also in a program that is closed or sold. The license, the copyright lines and [NOTICE](NOTICE) have
to stay with it, and a file that you change has to say so. The versions before stay under the GNU
General Public License v3.0.

To credit the library, name it with its author and its address:

> liballocator by Adrián Morelos,
> https://github.com/adrian-tech-enthusiast/liballocator

[CITATION.cff](CITATION.cff) has the same for a program that writes a list of references.

## Contact

Mr. Adrián Morelos, <adrian.tech.enthusiast@gmail.com>
