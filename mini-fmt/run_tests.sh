#!/usr/bin/env bash
set -u

CXX="${CXX:-g++}"
ROOT="$(cd "$(dirname "$0")" && pwd)"
BUILD="$ROOT/build"
mkdir -p "$BUILD"

set -e
"$CXX" -std=c++20 -O2 -Wall -Wextra -pedantic -I "$ROOT/include" \
  "$ROOT/tests/test_mini.cpp" -o "$BUILD/test_mini"
"$BUILD/test_mini"

FMT_INCLUDE="${FMT_INCLUDE:-$ROOT/../reference/fmt/include}"
if [ -d "$FMT_INCLUDE" ]; then
  set +e
  "$CXX" -std=c++20 -O2 -Wall -Wextra -pedantic -I "$ROOT/include" \
    -I "$FMT_INCLUDE" \
    "$ROOT/tests/differential.cpp" -o "$BUILD/differential"
  rc=$?
  set -e
  if [ "$rc" -eq 0 ]; then
    "$BUILD/differential"
  else
    echo "differential test was not built" >&2
  fi
else
  echo "differential test skipped: set FMT_INCLUDE to a fmt 12.2.1 include directory" >&2
fi

failed=0
for src in "$ROOT"/tests/compile_fail/*.cpp; do
  name="$(basename "$src" .cpp)"
  if "$CXX" -std=c++20 -fsyntax-only -I "$ROOT/include" "$src" \
      > "$BUILD/compile_fail_$name.log" 2>&1; then
    echo "FAIL compile-fail case compiled successfully: $name" >&2
    failed=1
  else
    echo "compile-fail ok: $name"
  fi
done

exit "$failed"
