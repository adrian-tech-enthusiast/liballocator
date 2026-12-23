# liballocator

| **Language** | **Coverage** |
|---|---|
| ![C11](.github/language.svg) | [![coverage](.github/coverage.svg)](https://github.com/adrian-tech-enthusiast/liballocator/actions/workflows/unit-tests.yml) |

A C library for all memory of a program: one place that allocates, resizes and frees. In
development, with no release yet.

## Features

- **Three functions** take the place of `malloc()`, `calloc()`, `realloc()` and `free()`.
- **The size is checked:** you give the number of items and the size of one. A 0 is refused, and so is
  a product that is too large for a `size_t`. Otherwise it would wrap around, and the block would be
  too short.
- **Nothing is added to a block.** AddressSanitizer and Valgrind see it as it is, and find a leak, a
  block that is freed twice, or one byte too many.
- **gcc's static analyzer sees through it,** with a small header for that check.
- **No dependencies:** plain C11 and its standard library.

## Requirements

You need a C compiler, such as `gcc` or `clang`.

## Installation

There is no release yet. To build the library yourself, clone the repository and run
`.github/build.sh install`, which writes to `/usr/local`, or to the folder in `PREFIX`:

```bash
git clone https://github.com/adrian-tech-enthusiast/liballocator.git
cd liballocator
.github/build.sh
sudo .github/build.sh install
sudo ldconfig
```

## Usage

### Example: a list that grows

```c
#include <stdio.h>
#include <stdlib.h>
#include <allocator.h>

int main(void) {
  // Room for 3 numbers.
  int *squares = allocator_allocate(3, sizeof(int));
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

```
The last square is 25.
```

A new block holds bytes that nobody set, as with `malloc()`. Give each value its start in a loop.

### gcc's static analyzer

`gcc -fanalyzer` knows `malloc()` and `free()` by their names, and says nothing about a leak behind
other functions. For that check, and only there, add the header that shows it what the three
functions do:

```bash
gcc -fanalyzer -Wsystem-headers -include allocator_analyzer.h -c my_program.c
```

Without `-Wsystem-headers`, gcc is silent about a leak on a path that ends in `return NULL;`: `NULL`
is a macro of a system header.

### Compiling

Save the example as `my_program.c`, and link it with the library:

```bash
gcc -o my_program my_program.c -lallocator
```

## API

Each function is described in [`include/allocator.h`](include/allocator.h):

| Function | What it does |
|---|---|
| `allocator_allocate()` | gives a block for a number of items |
| `allocator_resize()` | gives a block another size, and keeps what it holds |
| `allocator_free()` | frees a block |

## Contributing

Bug reports and pull requests are welcome.

1. Fork the repository, and create a branch for your change.
2. Make the change with a test for it, and run `.github/build.sh`, which builds the library and runs
   the tests.
3. Open a pull request that says what you changed and why.

## License

This library is licensed under the GNU General Public License v3.0. See [LICENSE](LICENSE).

## Contact

Mr. Adrián Morelos, <adrian.tech.enthusiast@gmail.com>
