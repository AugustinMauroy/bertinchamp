#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mini_html_parser.h"

#define MAX_LINT_ISSUES 256

static void print_usage(const char *prog) {
    fprintf(stderr, "Usage: %s <command> <file>\n", prog);
    fprintf(stderr, "\n");
    fprintf(stderr, "Commands:\n");
    fprintf(stderr, "  print   Parse and pretty-print the DOM tree\n");
    fprintf(stderr, "  color   Parse and pretty-print with syntax highlighting\n");
    fprintf(stderr, "  lint    Run lint rules and report issues\n");
    fprintf(stderr, "  text    Print all inner text content\n");
    fprintf(stderr, "\n");
    fprintf(stderr, "Examples:\n");
    fprintf(stderr, "  %s print index.html\n", prog);
    fprintf(stderr, "  %s color index.html\n", prog);
    fprintf(stderr, "  %s lint  index.html\n", prog);
    fprintf(stderr, "  %s text  index.html\n", prog);
}

static char *read_file(const char *path) {
    FILE *f;
    long fsize;
    char *buf;

    f = fopen(path, "r");
    if (!f) {
        perror(path);
        return NULL;
    }

    fseek(f, 0, SEEK_END);
    fsize = ftell(f);
    fseek(f, 0, SEEK_SET);

    if (fsize < 0) {
        fclose(f);
        return NULL;
    }

    buf = malloc((size_t)fsize + 1);
    if (!buf) {
        fprintf(stderr, "Out of memory\n");
        fclose(f);
        return NULL;
    }

    fread(buf, 1, (size_t)fsize, f);
    buf[fsize] = '\0';
    fclose(f);
    return buf;
}

static int cmd_print(const char *html) {
    ParserError error;
    Node *dom = html_parse_ex(html, &error);

    if (!dom) {
        fprintf(stderr, "error: byte %zu: %s\n", error.position, error.message);
        return EXIT_FAILURE;
    }

    node_print(dom, 0);
    node_free(dom);
    return EXIT_SUCCESS;
}

static int cmd_lint(const char *html) {
    LintIssue issues[MAX_LINT_ISSUES];
    int i;
    int count = html_lint(html, issues, MAX_LINT_ISSUES);
    int has_error = 0;

    if (count == 0) {
        printf("No issues found.\n");
        return EXIT_SUCCESS;
    }

    for (i = 0; i < count; i++) {
        const char *sev = lint_severity_to_string(issues[i].severity);
        printf("%s  [%s]  %s\n", sev, issues[i].rule, issues[i].message);
        if (issues[i].severity == LINT_SEVERITY_ERROR) {
            has_error = 1;
        }
    }

    printf("\n%d issue%s found.\n", count, count == 1 ? "" : "s");
    return has_error ? EXIT_FAILURE : EXIT_SUCCESS;
}

static int cmd_color(const char *html) {
    ParserError error;
    Node *dom = html_parse_ex(html, &error);

    if (!dom) {
        fprintf(stderr, "error: byte %zu: %s\n", error.position, error.message);
        return EXIT_FAILURE;
    }

    node_print_highlighted(dom, 0);
    node_free(dom);
    return EXIT_SUCCESS;
}

static int cmd_text(const char *html) {
    char buf[65536] = {0};
    ParserError error;
    Node *dom = html_parse_ex(html, &error);

    if (!dom) {
        fprintf(stderr, "error: byte %zu: %s\n", error.position, error.message);
        return EXIT_FAILURE;
    }

    node_inner_text(dom, buf, sizeof(buf));
    printf("%s\n", buf);
    node_free(dom);
    return EXIT_SUCCESS;
}

int main(int argc, char *argv[]) {
    const char *cmd;
    char *html;
    int ret;

    if (argc != 3) {
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }

    cmd  = argv[1];
    html = read_file(argv[2]);
    if (!html) {
        return EXIT_FAILURE;
    }

    if (strcmp(cmd, "print") == 0) {
        ret = cmd_print(html);
    } else if (strcmp(cmd, "color") == 0) {
        ret = cmd_color(html);
    } else if (strcmp(cmd, "lint") == 0) {
        ret = cmd_lint(html);
    } else if (strcmp(cmd, "text") == 0) {
        ret = cmd_text(html);
    } else {
        fprintf(stderr, "error: unknown command '%s'\n\n", cmd);
        print_usage(argv[0]);
        ret = EXIT_FAILURE;
    }

    free(html);
    return ret;
}
