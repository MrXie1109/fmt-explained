# mini::fmt

`mini::fmt` is the compact formatting library implemented from scratch in Part III of *{fmt} Explained*. It is a single header, [`include/mini/fmt.hpp`](include/mini/fmt.hpp), requires C++20, and has no dependency on {fmt}. The listings in the book are taken from this implementation.

## Implemented

- `mini::format(fmt, args...)`, `mini::format_to(std::string&, ...)`, and `vformat`;
- automatic, explicit numeric, and named arguments (`mini::arg`, `"name"_a`);
- integers, characters, Booleans, floating-point values, C strings, `std::string`, `std::string_view`, and `void*`;
- fill and alignment, sign, `#` (integers), `0`, width, precision, and dynamic width/precision;
- integer types `d/x/X/o/b/B/c`, floating-point types `e/E/f/F/g/G/a/A`, strings `s` and `?`, pointers `p`;
- user-defined types: specialize `mini::formatter<T>` and implement `parse` and `format`;
- `consteval` format-string checking through `basic_format_string<Args...>`;
- `dynamic_format_arg_store`, a dynamic argument store that owns strings and custom objects;
- `"..."_mcf` compile-time plans (a small `FMT_COMPILE`): build a `constexpr` instruction table; no format-string scanning at runtime;
- the `mini::runtime(s)` wrapper and `mini::format_error`.

## Deliberately not implemented

- locales, full Unicode width tables, combining characters, and bidirectional text;
- generic range/container formatters, tuple formatters, chrono, color, printf, and ostream support;
- `format_as`, wide characters, and Dragonbox-equivalent shortest conversion. Floating point uses `std::to_chars`; `long double` has ordinary and precision-aware support but no dedicated tests, and its output is not guaranteed to match {fmt}'s Dragonbox bit for bit;
- no-exceptions mode, allocators, printf-style `%` syntax, and the C API;
- {fmt}'s packed descriptors, type-erased function-pointer layout optimizations, and node-based `FMT_COMPILE`. Here `_mcf` is a **compile-time instruction table** (literal/field plus `format_specs`); fields are still read through `args_view`, so its performance is not in the same class as {fmt}'s node tree;
- `_mcf` falls back to runtime parsing for custom types or runtime named arguments;
- debug `?` currently ignores precision, and the character debug form does not escape a single quote; the float buffer is fixed at 512 bytes, so high-precision fixed output and extreme `long double` values report “floating-point formatting failed”.

Chapter 32 discusses each gap in turn.

## Building and testing

```bash
# From this repository's root. One compiler is enough for the standalone tests.
g++ -std=c++20 -O2 -Wall -Wextra -pedantic \
  -I mini-fmt/include mini-fmt/tests/test_mini.cpp -o mini-tests
./mini-tests

# Unit, differential, and compile-fail checks.
CXX=g++ bash mini-fmt/run_tests.sh
```

`tests/differential.cpp` formats each case with both `mini::format` and `fmt::format` and compares the output; it needs a clone of {fmt} 12.2.1's headers. Set `FMT_INCLUDE` to its `include` directory, or place the checkout at `../reference/fmt` relative to `mini-fmt/`. Every file under `tests/compile_fail/` must fail to compile.

## Layout

```text
include/mini/fmt.hpp          the single header
tests/test_mini.cpp           standalone unit tests (no fmt dependency)
tests/differential.cpp        checks against fmt 12.2.1
tests/compile_fail/*.cpp      checks that must fail to compile
run_tests.sh                  build and run the tests
```
