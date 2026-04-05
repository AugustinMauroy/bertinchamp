#include <assert.h>
#include <string.h>

#include "mini_html_parser.h"

int main(void) {
    const char *html = "<!DOCTYPE html><html><body><p>ok</p></body></html>";
    Node *dom = html_parse(html);

    assert(dom != NULL);
    assert(dom->child_count == 1);
    assert(dom->children[0]->type == NODE_ELEMENT);
    assert(strcmp(dom->children[0]->tag, "html") == 0);

    node_free(dom);
    return 0;
}
