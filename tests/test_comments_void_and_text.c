#include <assert.h>
#include <string.h>
#include "mini_html_parser.h"

int main(void) {
    const char *html =
        "<div>"
        "  hello"
        "  <!-- marker -->"
        "  <br>"
        "  <p>world</p>"
        "</div>";

    Node *dom = html_parse(html);
    assert(dom->child_count == 1);

    Node *div = dom->children[0];
    assert(strcmp(div->tag, "div") == 0);

    assert(div->child_count == 4);

    assert(div->children[0]->type == NODE_TEXT);
    assert(strcmp(div->children[0]->text, "hello") == 0);

    assert(div->children[1]->type == NODE_COMMENT);
    assert(strcmp(div->children[1]->text, "marker") == 0);

    assert(div->children[2]->type == NODE_ELEMENT);
    assert(strcmp(div->children[2]->tag, "br") == 0);
    assert(div->children[2]->child_count == 0);

    assert(div->children[3]->type == NODE_ELEMENT);
    assert(strcmp(div->children[3]->tag, "p") == 0);

    char text[128] = {0};
    node_inner_text(div, text, sizeof(text));
    assert(strcmp(text, "hello world ") == 0);

    node_free(dom);
    return 0;
}
