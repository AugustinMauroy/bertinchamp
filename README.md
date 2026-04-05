# mini_html_parser alias Bertinchamp

A small C project that parses a subset of HTML into a simple DOM-like tree.

This repository was built for fun and learning. It is now in maintenance mode:

- bug fixes may be accepted when easy and clearly correct
- no major new features are planned
- API and behavior are expected to stay stable

## Features

- Parse HTML into a tree of `Node` structures
- Handle element, text, comment, and declaration tokens
- Pretty-print parsed trees
- Print syntax-highlighted output in terminals
- Extract inner text from parsed nodes
- Find nodes by tag and attribute
- Run simple lint rules on HTML source

## Project Layout

- `include/mini_html_parser.h`: public API
- `src/mini_html_parser.c`: parser and utility implementation
- `src/main.c`: CLI entrypoint
- `tests/`: unit-style executable tests
- `scripts/test.sh`: compile and run tests
- `scripts/lint.sh`: strict compile-time lint checks

## Build

Build the CLI manually with `gcc`:

```bash
gcc -std=c11 -Wall -Wextra -Iinclude src/main.c src/mini_html_parser.c -o mini_html_parser
```

## CLI Usage

```bash
./mini_html_parser <command> <file>
```

Commands:

- `print`: parse and pretty-print the DOM tree
- `color`: parse and pretty-print with syntax highlighting
- `lint`: run lint rules and report issues
- `text`: print all inner text content

Example:

```bash
./mini_html_parser print index.html
./mini_html_parser lint index.html
```

## Test And Lint

Run tests:

```bash
./scripts/test.sh
```

Run lint checks:

```bash
./scripts/lint.sh
```

## API Example

```c
#include <stdio.h>
#include "mini_html_parser.h"

int main(void) {
    const char *html = "<div class='card'>Hello</div>";
    Node *dom = html_parse(html);
    if (!dom) {
        return 1;
    }

    node_print(dom, 0);
    node_free(dom);
    return 0;
}
```

## License

This project is licensed under the MIT License. See `LICENSE`.
