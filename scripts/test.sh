#!/bin/bash
set -e

count=0
for test_file in $(find tests -name '*.c'); do
    exe_file="${test_file%.c}.out"
    gcc -std=c11 -Wall -Wextra -Iinclude "$test_file" src/mini_html_parser.c -o "$exe_file"
    echo "Running test: $test_file"
    if ! "$exe_file"; then
        echo "Test failed: $test_file"
        exit 1
    fi
    rm "$exe_file"
    count=$((count + 1))
done

echo "All $count tests passed."