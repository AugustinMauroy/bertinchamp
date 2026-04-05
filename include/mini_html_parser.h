#ifndef MINI_HTML_PARSER_H
#define MINI_HTML_PARSER_H

#include <stddef.h>

#define MAX_TAG_NAME 64
#define MAX_ATTR_NAME 64
#define MAX_ATTR_VAL 256
#define MAX_TEXT 1024
#define MAX_ATTRS 32
#define MAX_CHILDREN 64

typedef struct {
    char name[MAX_ATTR_NAME];
    char value[MAX_ATTR_VAL];
} Attribute;

typedef enum {
    NODE_ELEMENT,
    NODE_TEXT,
    NODE_COMMENT
} NodeType;

typedef struct Node {
    NodeType type;
    char tag[MAX_TAG_NAME];
    char text[MAX_TEXT];
    Attribute attrs[MAX_ATTRS];
    int attr_count;
    struct Node *children[MAX_CHILDREN];
    int child_count;
    struct Node *parent;
} Node;

typedef enum {
    PARSER_OK = 0,
    PARSER_ERR_NULL_INPUT,
    PARSER_ERR_UNCLOSED_COMMENT,
    PARSER_ERR_UNEXPECTED_CLOSING_TAG,
    PARSER_ERR_UNCLOSED_TAG
} ParserErrorCode;

typedef struct {
    ParserErrorCode code;
    size_t position;
    char message[128];
} ParserError;

typedef enum {
    LINT_SEVERITY_WARNING = 0,
    LINT_SEVERITY_ERROR
} LintSeverity;

typedef struct {
    LintSeverity severity;
    char rule[48];
    char message[160];
} LintIssue;

Node *html_parse(const char *html);
Node *html_parse_ex(const char *html, ParserError *error);
void node_free(Node *n);
void node_print(const Node *n, int depth);
char *node_to_string(const Node *n);
void node_print_highlighted(const Node *n, int depth);
char *node_to_highlighted_string(const Node *n);
void node_find_by_tag(const Node *n, const char *tag, Node **results, int *count, int max);
void node_find_by_attr(const Node *n, const char *attr_name, const char *attr_val, Node **results, int *count, int max);
void node_inner_text(const Node *n, char *buf, size_t max);
const char *parser_error_code_to_string(ParserErrorCode code);
const char *lint_severity_to_string(LintSeverity severity);
int html_lint(const char *html, LintIssue *issues, int max_issues);

#endif
