#include <assert.h>
#include <string.h>

#include "mini_html_parser.h"

int main(void) {
    ParserError error;
    Node *dom;

    dom = html_parse_ex(NULL, &error);
    assert(dom == NULL);
    assert(error.code == PARSER_ERR_NULL_INPUT);

    dom = html_parse_ex("<div><!-- missing end", &error);
    assert(dom == NULL);
    assert(error.code == PARSER_ERR_UNCLOSED_COMMENT);

    dom = html_parse_ex("<div></span></div>", &error);
    assert(dom == NULL);
    assert(error.code == PARSER_ERR_UNEXPECTED_CLOSING_TAG);

    dom = html_parse_ex("<div><p>hello</p>", &error);
    assert(dom == NULL);
    assert(error.code == PARSER_ERR_UNCLOSED_TAG);

    dom = html_parse_ex("<div><p>ok</p></div>", &error);
    assert(dom != NULL);
    assert(error.code == PARSER_OK);
    node_free(dom);

    return 0;
}
