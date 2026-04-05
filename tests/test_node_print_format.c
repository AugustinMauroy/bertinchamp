#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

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

    char output[1024] = {0};
    char tmp_name[] = "/tmp/node_print_testXXXXXX";
    int tmp_fd = mkstemp(tmp_name);
    FILE *tmp;
    int saved_stdout;
    size_t nread;
    Node *dom;

    assert(tmp_fd >= 0);
    tmp = fdopen(tmp_fd, "w+");
    assert(tmp != NULL);

    dom = html_parse(html);
    assert(dom != NULL);

    fflush(stdout);
    saved_stdout = dup(STDOUT_FILENO);
    assert(saved_stdout >= 0);
    assert(dup2(tmp_fd, STDOUT_FILENO) >= 0);

    node_print(dom, 0);
    fflush(stdout);

    assert(dup2(saved_stdout, STDOUT_FILENO) >= 0);
    close(saved_stdout);

    rewind(tmp);
    nread = fread(output, 1, sizeof(output) - 1, tmp);
    output[nread] = '\0';

    assert(strcmp(output, expected) == 0);

    node_free(dom);
    fclose(tmp);
    unlink(tmp_name);
    return 0;
}
