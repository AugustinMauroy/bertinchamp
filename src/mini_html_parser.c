#include "mini_html_parser.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
    TOK_OPEN,
    TOK_CLOSE,
    TOK_SELF_CLOSE,
    TOK_TEXT,
    TOK_COMMENT,
    TOK_DECL,
    TOK_ERROR,
    TOK_EOF
} TokenType;

typedef struct {
    TokenType type;
    char tag[MAX_TAG_NAME];
    char text[MAX_TEXT];
    Attribute attrs[MAX_ATTRS];
    int attr_count;
    size_t position;
} Token;

typedef struct {
    const char *src;
    size_t pos;
    size_t len;
} Lexer;

typedef struct {
    char *data;
    size_t len;
    size_t cap;
} StringBuilder;

typedef struct {
    LintIssue *issues;
    int max_issues;
    int count;
} LintCollector;

#define ANSI_RESET "\x1b[0m"
#define ANSI_TAG "\x1b[36m"
#define ANSI_ATTR_NAME "\x1b[33m"
#define ANSI_ATTR_VALUE "\x1b[32m"
#define ANSI_TEXT "\x1b[37m"
#define ANSI_COMMENT "\x1b[90m"

static void safe_strncpy(char *dst, const char *src, size_t n) {
    strncpy(dst, src, n - 1);
    dst[n - 1] = '\0';
}

static void parser_error_set(ParserError *error, ParserErrorCode code, size_t position, const char *message) {
    if (!error) {
        return;
    }
    error->code = code;
    error->position = position;
    safe_strncpy(error->message, message, sizeof(error->message));
}

const char *parser_error_code_to_string(ParserErrorCode code) {
    switch (code) {
        case PARSER_OK:
            return "PARSER_OK";
        case PARSER_ERR_NULL_INPUT:
            return "PARSER_ERR_NULL_INPUT";
        case PARSER_ERR_UNCLOSED_COMMENT:
            return "PARSER_ERR_UNCLOSED_COMMENT";
        case PARSER_ERR_UNEXPECTED_CLOSING_TAG:
            return "PARSER_ERR_UNEXPECTED_CLOSING_TAG";
        case PARSER_ERR_UNCLOSED_TAG:
            return "PARSER_ERR_UNCLOSED_TAG";
        default:
            return "PARSER_ERR_UNKNOWN";
    }
}

const char *lint_severity_to_string(LintSeverity severity) {
    switch (severity) {
        case LINT_SEVERITY_WARNING:
            return "warning";
        case LINT_SEVERITY_ERROR:
            return "error";
        default:
            return "unknown";
    }
}

static void trim(char *s) {
    char *start;
    char *end;

    if (!s || !*s) {
        return;
    }

    start = s;
    while (*start && isspace((unsigned char)*start)) {
        start++;
    }
    if (start != s) {
        memmove(s, start, strlen(start) + 1);
    }

    end = s + strlen(s) - 1;
    while (end >= s && isspace((unsigned char)*end)) {
        *end = '\0';
        end--;
    }
}

static Node *node_new(NodeType type) {
    Node *n = calloc(1, sizeof(Node));
    if (!n) {
        fprintf(stderr, "Out of memory\n");
        exit(1);
    }
    n->type = type;
    return n;
}

static void node_add_child(Node *parent, Node *child) {
    if (parent->child_count >= MAX_CHILDREN) {
        return;
    }
    parent->children[parent->child_count++] = child;
    child->parent = parent;
}

void node_free(Node *n) {
    int i;

    if (!n) {
        return;
    }
    for (i = 0; i < n->child_count; i++) {
        node_free(n->children[i]);
    }
    free(n);
}

static void lexer_init(Lexer *l, const char *html) {
    l->src = html;
    l->pos = 0;
    l->len = strlen(html);
}

static char lexer_peek(Lexer *l) {
    return (l->pos < l->len) ? l->src[l->pos] : '\0';
}

static char lexer_advance(Lexer *l) {
    return (l->pos < l->len) ? l->src[l->pos++] : '\0';
}

static void lexer_skip_ws(Lexer *l) {
    while (l->pos < l->len && isspace((unsigned char)l->src[l->pos])) {
        l->pos++;
    }
}

static void lexer_read_name(Lexer *l, char *buf, size_t max) {
    size_t i = 0;
    while (l->pos < l->len && i < max - 1) {
        char c = l->src[l->pos];
        if (isalnum((unsigned char)c) || c == '-' || c == '_' || c == ':' || c == '.') {
            buf[i++] = (char)tolower((unsigned char)lexer_advance(l));
        } else {
            break;
        }
    }
    buf[i] = '\0';
}

static void lexer_read_attr_value(Lexer *l, char *buf, size_t max) {
    size_t i = 0;
    char quote = lexer_peek(l);

    if (quote == '"' || quote == '\'') {
        lexer_advance(l);
        while (l->pos < l->len && i < max - 1) {
            char c = lexer_advance(l);
            if (c == quote) {
                break;
            }
            buf[i++] = c;
        }
    } else {
        while (l->pos < l->len && i < max - 1) {
            char c = l->src[l->pos];
            if (isspace((unsigned char)c) || c == '>' || c == '/') {
                break;
            }
            buf[i++] = lexer_advance(l);
        }
    }
    buf[i] = '\0';
}

static int lexer_read_attrs(Lexer *l, Attribute *attrs, int max_attrs) {
    int count = 0;

    while (l->pos < l->len && count < max_attrs) {
        char c;

        lexer_skip_ws(l);
        c = lexer_peek(l);
        if (c == '>' || c == '/' || c == '\0') {
            break;
        }

        lexer_read_name(l, attrs[count].name, MAX_ATTR_NAME);
        if (attrs[count].name[0] == '\0') {
            lexer_advance(l);
            continue;
        }

        lexer_skip_ws(l);
        if (lexer_peek(l) == '=') {
            lexer_advance(l);
            lexer_skip_ws(l);
            lexer_read_attr_value(l, attrs[count].value, MAX_ATTR_VAL);
        } else {
            safe_strncpy(attrs[count].value, attrs[count].name, MAX_ATTR_VAL);
        }
        count++;
    }

    return count;
}

static Token lexer_next(Lexer *l, ParserError *error) {
    Token tok;
    size_t i;

    memset(&tok, 0, sizeof(tok));
    tok.position = l->pos;

    if (l->pos >= l->len) {
        tok.type = TOK_EOF;
        return tok;
    }

    if (lexer_peek(l) != '<') {
        i = 0;
        while (l->pos < l->len && lexer_peek(l) != '<' && i < MAX_TEXT - 1) {
            tok.text[i++] = lexer_advance(l);
        }
        tok.text[i] = '\0';
        trim(tok.text);
        tok.type = TOK_TEXT;
        return tok;
    }

    lexer_advance(l);

    if (lexer_peek(l) == '!') {
        if (l->pos + 2 < l->len && l->src[l->pos + 1] == '-' && l->src[l->pos + 2] == '-') {
            int closed = 0;

            l->pos += 3;
            i = 0;
            while (l->pos + 2 < l->len) {
                if (l->src[l->pos] == '-' && l->src[l->pos + 1] == '-' && l->src[l->pos + 2] == '>') {
                    l->pos += 3;
                    closed = 1;
                    break;
                }
                if (i < MAX_TEXT - 1) {
                    tok.text[i++] = l->src[l->pos];
                }
                l->pos++;
            }
            tok.text[i] = '\0';
            trim(tok.text);
            if (!closed) {
                parser_error_set(error, PARSER_ERR_UNCLOSED_COMMENT, tok.position, "Unclosed HTML comment");
                tok.type = TOK_ERROR;
                return tok;
            }

            tok.type = TOK_COMMENT;
            return tok;
        }

        /* Skip declarations like <!DOCTYPE html> */
        lexer_advance(l);
        while (l->pos < l->len && lexer_peek(l) != '>') {
            lexer_advance(l);
        }
        if (lexer_peek(l) == '>') {
            lexer_advance(l);
        }
        tok.type = TOK_DECL;
        return tok;
    }

    if (lexer_peek(l) == '/') {
        lexer_advance(l);
        lexer_skip_ws(l);
        lexer_read_name(l, tok.tag, MAX_TAG_NAME);
        while (l->pos < l->len && lexer_advance(l) != '>') {
        }
        tok.type = TOK_CLOSE;
        return tok;
    }

    lexer_skip_ws(l);
    lexer_read_name(l, tok.tag, MAX_TAG_NAME);
    lexer_skip_ws(l);
    tok.attr_count = lexer_read_attrs(l, tok.attrs, MAX_ATTRS);
    lexer_skip_ws(l);

    if (lexer_peek(l) == '/') {
        lexer_advance(l);
        tok.type = TOK_SELF_CLOSE;
    } else {
        tok.type = TOK_OPEN;
    }

    if (lexer_peek(l) == '>') {
        lexer_advance(l);
    }

    return tok;
}

static int is_void_element(const char *tag) {
    static const char *voids[] = {
        "area", "base", "br", "col", "embed", "hr", "img", "input",
        "link", "meta", "param", "source", "track", "wbr", NULL
    };
    int i;

    for (i = 0; voids[i]; i++) {
        if (strcmp(tag, voids[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

static int sb_init(StringBuilder *sb) {
    sb->cap = 256;
    sb->len = 0;
    sb->data = malloc(sb->cap);
    if (!sb->data) {
        return 0;
    }
    sb->data[0] = '\0';
    return 1;
}

static int sb_reserve(StringBuilder *sb, size_t extra) {
    char *new_data;
    size_t needed = sb->len + extra + 1;

    if (needed <= sb->cap) {
        return 1;
    }

    while (sb->cap < needed) {
        sb->cap *= 2;
    }

    new_data = realloc(sb->data, sb->cap);
    if (!new_data) {
        return 0;
    }

    sb->data = new_data;
    return 1;
}

static int sb_append_n(StringBuilder *sb, const char *s, size_t n) {
    if (!sb_reserve(sb, n)) {
        return 0;
    }
    memcpy(sb->data + sb->len, s, n);
    sb->len += n;
    sb->data[sb->len] = '\0';
    return 1;
}

static int sb_append(StringBuilder *sb, const char *s) {
    return sb_append_n(sb, s, strlen(s));
}

static int sb_appendf(StringBuilder *sb, const char *fmt, ...) {
    int written;
    va_list args;
    va_list args_copy;

    va_start(args, fmt);
    va_copy(args_copy, args);
    written = vsnprintf(NULL, 0, fmt, args_copy);
    va_end(args_copy);
    if (written < 0) {
        va_end(args);
        return 0;
    }
    if (!sb_reserve(sb, (size_t)written)) {
        va_end(args);
        return 0;
    }
    vsnprintf(sb->data + sb->len, sb->cap - sb->len, fmt, args);
    sb->len += (size_t)written;
    va_end(args);
    return 1;
}

static int sb_append_indent(StringBuilder *sb, int depth) {
    int i;
    for (i = 0; i < depth; i++) {
        if (!sb_append(sb, "  ")) {
            return 0;
        }
    }
    return 1;
}

static int node_render_to_builder_ex(const Node *n, int depth, StringBuilder *sb, int highlight) {
    int i;
    int inline_text;

    if (!n) {
        return 1;
    }

    switch (n->type) {
        case NODE_ELEMENT:
            if (strcmp(n->tag, "#document") == 0) {
                for (i = 0; i < n->child_count; i++) {
                    if (!node_render_to_builder_ex(n->children[i], depth, sb, highlight)) {
                        return 0;
                    }
                }
                return 1;
            }

            if (!sb_append_indent(sb, depth)) {
                return 0;
            }
            if (highlight) {
                if (!sb_appendf(sb, ANSI_TAG "<%s" ANSI_RESET, n->tag)) {
                    return 0;
                }
            } else {
                if (!sb_appendf(sb, "<%s", n->tag)) {
                    return 0;
                }
            }

            for (i = 0; i < n->attr_count; i++) {
                if (highlight) {
                    if (!sb_appendf(sb, " " ANSI_ATTR_NAME "%s" ANSI_RESET "=" ANSI_ATTR_VALUE "\"%s\"" ANSI_RESET,
                                    n->attrs[i].name, n->attrs[i].value)) {
                        return 0;
                    }
                } else {
                    if (!sb_appendf(sb, " %s=\"%s\"", n->attrs[i].name, n->attrs[i].value)) {
                        return 0;
                    }
                }
            }

            if (is_void_element(n->tag)) {
                if (highlight) {
                    return sb_append(sb, ANSI_TAG " />" ANSI_RESET "\n");
                }
                return sb_append(sb, " />\n");
            }

            if (n->child_count == 0) {
                if (highlight) {
                    if (!sb_append(sb, ANSI_TAG ">" ANSI_RESET)) {
                        return 0;
                    }
                    return sb_appendf(sb, ANSI_TAG "</%s>" ANSI_RESET "\n", n->tag);
                }
                return sb_appendf(sb, "></%s>\n", n->tag);
            }

            inline_text = (n->child_count == 1 && n->children[0]->type == NODE_TEXT);
            if (inline_text) {
                if (highlight) {
                    if (!sb_append(sb, ANSI_TAG ">" ANSI_RESET)) {
                        return 0;
                    }
                    if (!sb_appendf(sb, ANSI_TEXT "%s" ANSI_RESET, n->children[0]->text)) {
                        return 0;
                    }
                    return sb_appendf(sb, ANSI_TAG "</%s>" ANSI_RESET "\n", n->tag);
                }
                return sb_appendf(sb, ">%s</%s>\n", n->children[0]->text, n->tag);
            }

            if (highlight) {
                if (!sb_append(sb, ANSI_TAG ">" ANSI_RESET "\n")) {
                    return 0;
                }
            } else if (!sb_append(sb, ">\n")) {
                return 0;
            }
            for (i = 0; i < n->child_count; i++) {
                if (!node_render_to_builder_ex(n->children[i], depth + 1, sb, highlight)) {
                    return 0;
                }
            }
            if (!sb_append_indent(sb, depth)) {
                return 0;
            }
            if (highlight) {
                return sb_appendf(sb, ANSI_TAG "</%s>" ANSI_RESET "\n", n->tag);
            }
            return sb_appendf(sb, "</%s>\n", n->tag);

        case NODE_TEXT:
            if (!sb_append_indent(sb, depth)) {
                return 0;
            }
            if (highlight) {
                return sb_appendf(sb, ANSI_TEXT "%s" ANSI_RESET "\n", n->text);
            }
            return sb_appendf(sb, "%s\n", n->text);

        case NODE_COMMENT:
            if (!sb_append_indent(sb, depth)) {
                return 0;
            }
            if (highlight) {
                return sb_appendf(sb, ANSI_COMMENT "<!-- %s -->" ANSI_RESET "\n", n->text);
            }
            return sb_appendf(sb, "<!-- %s -->\n", n->text);
    }

    return 1;
}

static void lint_add_issue(LintCollector *collector, LintSeverity severity, const char *rule, const char *message) {
    LintIssue *issue;

    if (!collector) {
        return;
    }

    if (collector->count >= collector->max_issues || !collector->issues) {
        collector->count++;
        return;
    }

    issue = &collector->issues[collector->count];
    issue->severity = severity;
    safe_strncpy(issue->rule, rule, sizeof(issue->rule));
    safe_strncpy(issue->message, message, sizeof(issue->message));
    collector->count++;
}

static int lint_has_attr(const Node *n, const char *attr_name) {
    int i;

    for (i = 0; i < n->attr_count; i++) {
        if (strcmp(n->attrs[i].name, attr_name) == 0) {
            return 1;
        }
    }
    return 0;
}

static void lint_visit_tree(const Node *n, LintCollector *collector) {
    int i;
    char message[160];

    if (!n) {
        return;
    }

    if (n->type == NODE_ELEMENT) {
        /* ── rule: duplicate-attribute ───────────────────────── */
        /* ── rule: empty-attribute-value ────────────────────── */
        for (i = 0; i < n->attr_count; i++) {
            int j;

            if (n->attrs[i].value[0] == '\0') {
                snprintf(message, sizeof(message),
                         "Element <%s> has empty value for attribute '%s'", n->tag, n->attrs[i].name);
                lint_add_issue(collector, LINT_SEVERITY_WARNING, "empty-attribute-value", message);
            }

            for (j = i + 1; j < n->attr_count; j++) {
                if (strcmp(n->attrs[i].name, n->attrs[j].name) == 0) {
                    snprintf(message, sizeof(message),
                             "Element <%s> has duplicate attribute '%s'", n->tag, n->attrs[i].name);
                    lint_add_issue(collector, LINT_SEVERITY_WARNING, "duplicate-attribute", message);
                    break;
                }
            }
        }

        /* ── rule: img-missing-alt ───────────────────────────── */
        if (strcmp(n->tag, "img") == 0 && !lint_has_attr(n, "alt")) {
            snprintf(message, sizeof(message),
                     "Element <img> is missing required 'alt' attribute (accessibility)");
            lint_add_issue(collector, LINT_SEVERITY_ERROR, "img-missing-alt", message);
        }

        /* ── rule: anchor-missing-href ───────────────────────── */
        if (strcmp(n->tag, "a") == 0 && !lint_has_attr(n, "href")) {
            snprintf(message, sizeof(message),
                     "Element <a> is missing 'href' attribute");
            lint_add_issue(collector, LINT_SEVERITY_WARNING, "anchor-missing-href", message);
        }

        /* ── rule: deprecated-tag ────────────────────────────── */
        {
            static const char *deprecated[] = {
                "center", "font", "marquee", "strike", "tt", "big", "blink",
                "dir", "acronym", "basefont", "isindex", "listing", "xmp", NULL
            };
            int d;
            for (d = 0; deprecated[d]; d++) {
                if (strcmp(n->tag, deprecated[d]) == 0) {
                    snprintf(message, sizeof(message),
                             "Element <%s> is deprecated in HTML5", n->tag);
                    lint_add_issue(collector, LINT_SEVERITY_WARNING, "deprecated-tag", message);
                    break;
                }
            }
        }

        /* ── rule: inline-style ──────────────────────────────── */
        if (lint_has_attr(n, "style")) {
            snprintf(message, sizeof(message),
                     "Element <%s> uses inline 'style' attribute; prefer external CSS", n->tag);
            lint_add_issue(collector, LINT_SEVERITY_WARNING, "inline-style", message);
        }

        /* ── rule: empty-block-element ───────────────────────── */
        if (n->child_count == 0) {
            static const char *blocks[] = {
                "div", "section", "article", "main", "nav", "header",
                "footer", "aside", "ul", "ol", "table", "form", NULL
            };
            int b;
            for (b = 0; blocks[b]; b++) {
                if (strcmp(n->tag, blocks[b]) == 0) {
                    snprintf(message, sizeof(message),
                             "Element <%s> is empty", n->tag);
                    lint_add_issue(collector, LINT_SEVERITY_WARNING, "empty-block-element", message);
                    break;
                }
            }
        }

        /* ── rule: missing-lang ──────────────────────────────── */
        if (strcmp(n->tag, "html") == 0 && !lint_has_attr(n, "lang")) {
            snprintf(message, sizeof(message),
                     "Element <html> is missing 'lang' attribute (accessibility/i18n)");
            lint_add_issue(collector, LINT_SEVERITY_WARNING, "missing-lang", message);
        }
    }

    for (i = 0; i < n->child_count; i++) {
        lint_visit_tree(n->children[i], collector);
    }
}

Node *html_parse_ex(const char *html, ParserError *error) {
    Lexer l;
    Node *root;
    Node *current;

    if (error) {
        parser_error_set(error, PARSER_OK, 0, "OK");
    }

    if (!html) {
        parser_error_set(error, PARSER_ERR_NULL_INPUT, 0, "Input HTML is NULL");
        return NULL;
    }

    lexer_init(&l, html);

    root = node_new(NODE_ELEMENT);
    safe_strncpy(root->tag, "#document", MAX_TAG_NAME);
    current = root;

    for (;;) {
        Node *en;
        Token tok = lexer_next(&l, error);

        if (tok.type == TOK_EOF) {
            break;
        }
        if (tok.type == TOK_ERROR) {
            node_free(root);
            return NULL;
        }

        if (tok.type == TOK_DECL) {
            continue;
        }

        if (tok.type == TOK_TEXT) {
            Node *tn;
            if (tok.text[0] == '\0') {
                continue;
            }
            tn = node_new(NODE_TEXT);
            safe_strncpy(tn->text, tok.text, MAX_TEXT);
            node_add_child(current, tn);
            continue;
        }

        if (tok.type == TOK_COMMENT) {
            Node *cn = node_new(NODE_COMMENT);
            safe_strncpy(cn->text, tok.text, MAX_TEXT);
            node_add_child(current, cn);
            continue;
        }

        if (tok.type == TOK_OPEN) {
            en = node_new(NODE_ELEMENT);
            safe_strncpy(en->tag, tok.tag, MAX_TAG_NAME);
            en->attr_count = tok.attr_count;
            memcpy(en->attrs, tok.attrs, (size_t)tok.attr_count * sizeof(Attribute));
            node_add_child(current, en);
            if (!is_void_element(tok.tag)) {
                current = en;
            }
            continue;
        }

        if (tok.type == TOK_SELF_CLOSE) {
            en = node_new(NODE_ELEMENT);
            safe_strncpy(en->tag, tok.tag, MAX_TAG_NAME);
            en->attr_count = tok.attr_count;
            memcpy(en->attrs, tok.attrs, (size_t)tok.attr_count * sizeof(Attribute));
            node_add_child(current, en);
            continue;
        }

        if (tok.type == TOK_CLOSE) {
            Node *p;

            if (tok.tag[0] == '\0') {
                parser_error_set(error, PARSER_ERR_UNEXPECTED_CLOSING_TAG, tok.position, "Malformed closing tag");
                node_free(root);
                return NULL;
            }

            p = current;
            while (p && p != root && strcmp(p->tag, tok.tag) != 0) {
                p = p->parent;
            }
            if (!p || p == root) {
                parser_error_set(error, PARSER_ERR_UNEXPECTED_CLOSING_TAG, tok.position, "Unexpected closing tag");
                node_free(root);
                return NULL;
            }
            current = p->parent ? p->parent : root;
        }
    }

    if (current != root) {
        parser_error_set(error, PARSER_ERR_UNCLOSED_TAG, l.pos, "Unclosed tag at end of input");
        node_free(root);
        return NULL;
    }

    return root;
}

Node *html_parse(const char *html) {
    return html_parse_ex(html, NULL);
}

void node_print(const Node *n, int depth) {
    StringBuilder sb;

    if (!sb_init(&sb)) {
        return;
    }

    if (!node_render_to_builder_ex(n, depth, &sb, 0)) {
        free(sb.data);
        return;
    }

    fputs(sb.data, stdout);
    free(sb.data);
}

char *node_to_string(const Node *n) {
    StringBuilder sb;

    if (!sb_init(&sb)) {
        return NULL;
    }

    if (!node_render_to_builder_ex(n, 0, &sb, 0)) {
        free(sb.data);
        return NULL;
    }

    return sb.data;
}

void node_print_highlighted(const Node *n, int depth) {
    StringBuilder sb;

    if (!sb_init(&sb)) {
        return;
    }

    if (!node_render_to_builder_ex(n, depth, &sb, 1)) {
        free(sb.data);
        return;
    }

    fputs(sb.data, stdout);
    free(sb.data);
}

char *node_to_highlighted_string(const Node *n) {
    StringBuilder sb;

    if (!sb_init(&sb)) {
        return NULL;
    }

    if (!node_render_to_builder_ex(n, 0, &sb, 1)) {
        free(sb.data);
        return NULL;
    }

    return sb.data;
}

int html_lint(const char *html, LintIssue *issues, int max_issues) {
    ParserError error;
    Node *dom;
    LintCollector collector;

    collector.issues = (issues && max_issues > 0) ? issues : NULL;
    collector.max_issues = (max_issues > 0) ? max_issues : 0;
    collector.count = 0;

    dom = html_parse_ex(html, &error);
    if (!dom) {
        char message[160];
        snprintf(message, sizeof(message), "Parse error at byte %zu: %s", error.position, error.message);
        lint_add_issue(&collector, LINT_SEVERITY_ERROR, "parse-error", message);
        return (collector.count > collector.max_issues) ? collector.max_issues : collector.count;
    }

    lint_visit_tree(dom, &collector);
    node_free(dom);

    return (collector.count > collector.max_issues) ? collector.max_issues : collector.count;
}

void node_find_by_tag(const Node *n, const char *tag, Node **results, int *count, int max) {
    int i;

    if (!n || *count >= max) {
        return;
    }
    if (n->type == NODE_ELEMENT && strcmp(n->tag, tag) == 0) {
        results[(*count)++] = (Node *)n;
    }
    for (i = 0; i < n->child_count; i++) {
        node_find_by_tag(n->children[i], tag, results, count, max);
    }
}

void node_find_by_attr(const Node *n, const char *attr_name, const char *attr_val, Node **results, int *count, int max) {
    int i;

    if (!n || *count >= max) {
        return;
    }

    if (n->type == NODE_ELEMENT) {
        i = 0;
        while (i < n->attr_count && strcmp(n->attrs[i].name, attr_name) != 0) {
            i++;
        }
        if (i < n->attr_count && (attr_val == NULL || strcmp(n->attrs[i].value, attr_val) == 0)) {
            results[(*count)++] = (Node *)n;
        }
    }

    for (i = 0; i < n->child_count; i++) {
        node_find_by_attr(n->children[i], attr_name, attr_val, results, count, max);
    }
}

void node_inner_text(const Node *n, char *buf, size_t max) {
    size_t used;
    size_t available;
    int i;

    if (!n || !buf || max == 0) {
        return;
    }

    if (n->type == NODE_TEXT) {
        used = strlen(buf);
        if (used >= max - 1) {
            return;
        }
        available = max - used - 1;
        strncat(buf, n->text, available);

        used = strlen(buf);
        if (used >= max - 1) {
            return;
        }
        available = max - used - 1;
        strncat(buf, " ", available);
        return;
    }

    for (i = 0; i < n->child_count; i++) {
        node_inner_text(n->children[i], buf, max);
    }
}
