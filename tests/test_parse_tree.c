#include <assert.h>
#include <string.h>
#include "mini_html_parser.h"

int main(void) {
    const char *html = "<div id='root'><p>Hello</p><span>World</span></div>";

    Node *dom = html_parse(html);

    assert(dom != NULL);
    assert(dom->child_count == 1);

    Node *div = dom->children[0];
    assert(div->type == NODE_ELEMENT);
    assert(strcmp(div->tag, "div") == 0);
    assert(div->attr_count == 1);
    assert(strcmp(div->attrs[0].name, "id") == 0);
    assert(strcmp(div->attrs[0].value, "root") == 0);

    assert(div->child_count == 2);
    assert(strcmp(div->children[0]->tag, "p") == 0);
    assert(strcmp(div->children[1]->tag, "span") == 0);

    assert(div->children[0]->child_count == 1);
    assert(div->children[0]->children[0]->type == NODE_TEXT);
    assert(strcmp(div->children[0]->children[0]->text, "Hello") == 0);

    assert(div->children[1]->child_count == 1);
    assert(div->children[1]->children[0]->type == NODE_TEXT);
    assert(strcmp(div->children[1]->children[0]->text, "World") == 0);

    node_free(dom);
    return 0;
}
