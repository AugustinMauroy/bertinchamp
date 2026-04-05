#include <assert.h>
#include <stdlib.h>
#include <string.h>

#include "mini_html_parser.h"

int main(void) {
    const char *html = "<div id='root'><p>Hello</p><br><!-- marker --><span>World</span></div>";
    const char *expected =
        "<div id=\"root\">\n"
        "  <p>Hello</p>\n"
        "  <br />\n"
        "  <!-- marker -->\n"
        "  <span>World</span>\n"
        "</div>\n";

    Node *dom = html_parse(html);
    char *rendered;

    assert(dom != NULL);

    rendered = node_to_string(dom);
    assert(rendered != NULL);
    assert(strcmp(rendered, expected) == 0);

    free(rendered);
    node_free(dom);
    return 0;
}
