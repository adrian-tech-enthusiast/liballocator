# Upgrading liballocator

What a program has to change for each new major version of liballocator, with the newest first.

## From version 3 to version 4

The functions for blocks give the same blocks as before, and every allocator works as before, bit
for bit. The types say more:

| Version 3 | Version 4 |
|---|---|
| A status is an `int`: 0, or 1 for every reason | It is an `enum allocator_status`: `ALLOCATOR_OK`, `ALLOCATOR_BAD_ARGUMENT`, `ALLOCATOR_NO_MEMORY`, `ALLOCATOR_TOO_LARGE` or `ALLOCATOR_TOO_LATE`. `allocator_status_text()` has a sentence for each |
| A yes or no is an `int` | It is a `bool` of `<stdbool.h>` |

`ALLOCATOR_OK` is 0, so a program that compares with 0 works as before. A program that compares with
1 has to change that: a second allocator is refused with `ALLOCATOR_TOO_LATE`, which is another
number.

The compiler reports each of these calls:

| Version 3 | Version 4 |
|---|---|
| `allocator_blocks_overlap()`, `allocator_blocks_are_apart()` | `allocator_are_overlapping()`, `allocator_are_apart()` |
| `larger = allocator_make_room(items, count, &capacity, sizeof(*items))` | a `struct allocator_list`: `allocator_list_start(&list, sizeof(struct item))` once, and `place = allocator_list_add(&list)` for each item |
| `allocator_pool_start(pool, memory, size, block_size)` | `allocator_pool_start(pool, block_size, memory, size)` |
| `allocator_strict_start(strict, source, kept_size)` | `allocator_strict_start(strict, kept_size, source)` |
| `unit_test_run_groups(groups, count, allocator_counter_blocks_of_context, counter)`, after `allocator_counter_install(counter)` | `allocator_counter_run_groups(groups, count)`, which does both |
| `allocator_counter_fail_each(counter, job, context, most_rounds)`, and `allocator_counter_fail_from_each()` in the same way | `allocator_counter_fail_each(counter, most_rounds, job, context)` |
| `allocator_stress_run(stress, job, context, most_rounds)` | `allocator_stress_run(stress, most_rounds, job, context)` |
| `allocator_stress_repeat(stress, job, context, round)` | `allocator_stress_repeat(stress, round, job, context)` |
| `is_right = allocator_counter_fail_both_ways(counter, &job, text, sizeof(text))` | `result = allocator_counter_fail_both_ways(counter, &job)`, a struct with `is_right` and `text` |
| `is_right = allocator_counter_describe(&report, request_count, text, sizeof(text))` | `result = allocator_counter_describe(request_count, &report)`, the same struct |

**The counter, the strict and the stress allocator are a library of their own,** `liballocator_test`.
A finished program doesn't need it. A test links it before the first one:
`-lallocator_test -lallocator`.

The counter has four headers now. `allocator_counter.h` has what most tests need, and doesn't
include the others:

| Header | What moved there |
|---|---|
| `allocator_counter_failures.h` | `allocator_counter_fail_once()`, `_from()`, `_none()`, `_each()` and `_from_each()`, `allocator_counter_describe()` |
| `allocator_counter_limits.h` | `allocator_counter_start_measuring()`, `_bytes()`, `_peak()`, `_limit_total()` and `_limit_block()` |
| `allocator_counter_groups.h` | nothing. It is new, has `allocator_counter_run_groups()`, and needs libtest 4 or later |

New calls make a block for one type, without a `sizeof`: `allocator_allocate_double()`, and the same
for `size_t`, `int`, `char` and `float`, each also with `_zeroed` in its name. A table of `double` or
`size_t` takes its rows and columns: `allocator_allocate_double_table()`. A text takes its length:
`allocator_allocate_text()` adds the closing zero byte. The old calls stay.

One call starts an allocator and sets it for the program, in the place of `_start()`, `_functions()`
and `allocator_set()`: `allocator_arena_install()`, `allocator_pool_install()`,
`allocator_strict_install()`, `allocator_stress_install()` and
`allocator_counter_install_measuring()`. The three old steps stay, for an allocator in front of
another one.

The functions of `allocator_size.h` and `allocator_overlap.h` stand in the headers now. A library
that calls nothing else needs only the two files, and can take `-lallocator` away.

These calls still compile, and get another answer:

| Version 3 | Version 4 |
|---|---|
| `allocator_counter_limit_total()` and `allocator_counter_limit_block()` took a limit of 0, which refused every request | They give `ALLOCATOR_BAD_ARGUMENT`, and the old limit stays. `ALLOCATOR_NO_LIMIT` takes a limit away |

## From version 2 to version 3

Two types have new names. A program that only hands its function over doesn't name them, so it
compiles as before:

| Version 2 | Version 3 |
|---|---|
| `allocator_job` | `allocator_job_function` |
| `allocator_report` | `allocator_report_function` |

A test program that has a counter of its own in one of its files, and a function that hands its
number of blocks to a test runner, needs neither any more: there are
`allocator_counter_of_program()` and `allocator_counter_blocks_of_context()`.

## From version 1 to version 2

The four functions for blocks work as before, bit for bit. The compiler reports each of these calls:

| Version 1 | Version 2 |
|---|---|
| `allocator_strict_start(strict, source, kept_size, report, context)` | `allocator_strict_start(strict, source, kept_size)`, and then `allocator_strict_set_report(strict, report, context)` |
| `allocator_stress_run(stress, job, context, most_rounds, seed)` | `allocator_stress_run(stress, job, context, most_rounds)`; for another seed than 1, `allocator_stress_set_seed(stress, seed)` before it |
| `allocator_pool_start(pool, memory, size, block_size, larger)` | `allocator_pool_start(pool, memory, size, block_size)`, and then `allocator_pool_set_larger(pool, larger)` unless it was `NULL` |
| `allocator_pool_blocks()`, `allocator_pool_peak()` | `allocator_pool_capacity()`, `allocator_pool_needed_blocks()` |
| `allocator_arena_peak()` | `allocator_arena_needed_size()` |

These calls still compile, and get another answer:

| Version 1 | Version 2 |
|---|---|
| `allocator_counter_bytes()` and `allocator_counter_peak()` gave 0 for a counter that doesn't measure | They give `SIZE_MAX` |
| `allocator_counter_fail_each()` found nothing wrong with a job that asked the counter for no memory | The first round is wrong |
| It missed a block that is freed twice when other blocks were in use before the run | The round is wrong |
| A run of the stress allocator that couldn't start had a `problem_count` of 0 | It is 1 |
| `allocator_stress_run()` with 0 rounds of each kind played the random rounds, and `allocator_stress_repeat()` played a round that doesn't exist, without a failure | Both say `ALLOCATOR_STRESS_NOT_RUN` |
| The `done_count` of a run left out the two rounds in which only the source refused a request | It counts them |
| `allocator_strict_finish()` counted a block that is left again in each call | It counts the block once, and again when it got another size since |
| A counter, a strict or a stress allocator started with itself as its source, and called itself without end | The start gives 1 |
| Pools that stand behind each other in a circle were started, and called each other without end | `allocator_pool_set_larger()` gives 1 for the one that would close the circle |
| `NULL` in place of the allocator ended the program in most functions | A status is 1, a number is `SIZE_MAX`, and there are no functions |

A test that sets a counter at its start needs only one call now, `allocator_counter_install()`.
