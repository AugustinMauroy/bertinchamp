#include <assert.h>
#include <string.h>
#include "mini_html_parser.h"

int main(void) {
    const char *html =
        "<section>"
        "  <a href='https://example.com' data-x=42>link</a>"
        "  <input disabled>"
        "  <a href='https://other.test'>other</a>"
        "</section>";

    Node *dom = html_parse(html);

    Node *results[8] = {0};
    int count = 0;

    node_find_by_tag(dom, "a", results, &count, 8);
    assert(count == 2);
    assert(strcmp(results[0]->tag, "a") == 0);
    assert(strcmp(results[1]->tag, "a") == 0);

    count = 0;
    memset(results, 0, sizeof(results));
    node_find_by_attr(dom, "href", "https://example.com", results, &count, 8);
    assert(count == 1);
    assert(strcmp(results[0]->tag, "a") == 0);

    count = 0;
    memset(results, 0, sizeof(results));
    node_find_by_attr(dom, "disabled", NULL, results, &count, 8);
    assert(count == 1);
    assert(strcmp(results[0]->tag, "input") == 0);
    assert(results[0]->attr_count == 1);
    assert(strcmp(results[0]->attrs[0].name, "disabled") == 0);
    assert(strcmp(results[0]->attrs[0].value, "disabled") == 0);

    node_free(dom);
    return 0;
}
