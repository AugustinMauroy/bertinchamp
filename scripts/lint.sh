#!/bin/bash
set -euo pipefail

CFLAGS=(
  -std=c11
  -Wall
  -Wextra
  -Wpedantic
  -Wshadow
  -Wconversion
  -Wstrict-prototypes
  -Wmissing-prototypes
  -Werror
  -Iinclude
)

echo "Linting library sources..."
for src in src/*.c; do
  echo "  gcc -fsyntax-only $src"
  gcc "${CFLAGS[@]}" -fsyntax-only "$src"
done

echo "Linting tests..."
for test_file in tests/*.c; do
  echo "  gcc -fsyntax-only $test_file"
  gcc "${CFLAGS[@]}" -fsyntax-only "$test_file"
done

echo "Lint passed."
