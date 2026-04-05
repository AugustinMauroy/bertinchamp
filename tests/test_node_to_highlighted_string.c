#include <assert.h>
#include <stdlib.h>
#include <string.h>

#include "mini_html_parser.h"

int main(void) {
    const char *html = "<div id='root'><p>Hello</p><!-- note --></div>";
    const char *expected =
        "\x1b[36m<div\x1b[0m \x1b[33mid\x1b[0m=\x1b[32m\"root\"\x1b[0m\x1b[36m>\x1b[0m\n"
        "  \x1b[36m<p\x1b[0m\x1b[36m>\x1b[0m\x1b[37mHello\x1b[0m\x1b[36m</p>\x1b[0m\n"
        "  \x1b[90m<!-- note -->\x1b[0m\n"
        "\x1b[36m</div>\x1b[0m\n";

    Node *dom = html_parse(html);
    char *rendered;

    assert(dom != NULL);

    rendered = node_to_highlighted_string(dom);
    assert(rendered != NULL);
    assert(strcmp(rendered, expected) == 0);

    free(rendered);
    node_free(dom);
    return 0;
}
