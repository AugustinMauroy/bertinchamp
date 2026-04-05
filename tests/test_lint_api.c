#include <assert.h>
#include <string.h>

#include "mini_html_parser.h"

/* Helper: returns the first issue whose rule matches */
static const LintIssue *find_issue(const LintIssue *issues, int count, const char *rule) {
    int i;
    for (i = 0; i < count; i++) {
        if (strcmp(issues[i].rule, rule) == 0) {
            return &issues[i];
        }
    }
    return NULL;
}

int main(void) {
    LintIssue issues[16];
    int count;
    const LintIssue *issue;

    /* ── severity helpers ──────────────────────────────── */
    assert(strcmp(lint_severity_to_string(LINT_SEVERITY_WARNING), "warning") == 0);
    assert(strcmp(lint_severity_to_string(LINT_SEVERITY_ERROR),   "error")   == 0);

    /* ── parse-error ───────────────────────────────────── */
    count = html_lint("<div></span>", issues, 16);
    assert(count == 1);
    issue = find_issue(issues, count, "parse-error");
    assert(issue != NULL);
    assert(issue->severity == LINT_SEVERITY_ERROR);
    assert(strstr(issue->message, "Parse error") != NULL);

    /* ── clean HTML emits no issues ────────────────────── */
    count = html_lint("<p>ok</p>", issues, 16);
    assert(count == 0);

    /* ── empty-attribute-value ─────────────────────────── */
    count = html_lint("<div class=''></div>", issues, 16);
    issue = find_issue(issues, count, "empty-attribute-value");
    assert(issue != NULL);
    assert(issue->severity == LINT_SEVERITY_WARNING);
    assert(strstr(issue->message, "empty value") != NULL);

    /* ── duplicate-attribute ───────────────────────────── */
    count = html_lint("<span id='a' id='b'>x</span>", issues, 16);
    issue = find_issue(issues, count, "duplicate-attribute");
    assert(issue != NULL);
    assert(issue->severity == LINT_SEVERITY_WARNING);
    assert(strstr(issue->message, "duplicate") != NULL);

    /* ── img-missing-alt ───────────────────────────────── */
    count = html_lint("<img src='photo.jpg'>", issues, 16);
    issue = find_issue(issues, count, "img-missing-alt");
    assert(issue != NULL);
    assert(issue->severity == LINT_SEVERITY_ERROR);

    /* img with alt attribute should not trigger the rule */
    count = html_lint("<img src='photo.jpg' alt='a cat'>", issues, 16);
    assert(find_issue(issues, count, "img-missing-alt") == NULL);

    /* ── anchor-missing-href ───────────────────────────── */
    count = html_lint("<a>click me</a>", issues, 16);
    issue = find_issue(issues, count, "anchor-missing-href");
    assert(issue != NULL);
    assert(issue->severity == LINT_SEVERITY_WARNING);

    count = html_lint("<a href='#'>link</a>", issues, 16);
    assert(find_issue(issues, count, "anchor-missing-href") == NULL);

    /* ── deprecated-tag ────────────────────────────────── */
    count = html_lint("<center>text</center>", issues, 16);
    issue = find_issue(issues, count, "deprecated-tag");
    assert(issue != NULL);
    assert(strstr(issue->message, "deprecated") != NULL);

    count = html_lint("<font color='red'>text</font>", issues, 16);
    assert(find_issue(issues, count, "deprecated-tag") != NULL);

    /* ── inline-style ──────────────────────────────────── */
    count = html_lint("<p style='color:red'>text</p>", issues, 16);
    issue = find_issue(issues, count, "inline-style");
    assert(issue != NULL);
    assert(issue->severity == LINT_SEVERITY_WARNING);

    /* ── empty-block-element ───────────────────────────── */
    count = html_lint("<div></div>", issues, 16);
    issue = find_issue(issues, count, "empty-block-element");
    assert(issue != NULL);
    assert(issue->severity == LINT_SEVERITY_WARNING);

    /* non-empty block should not trigger the rule */
    count = html_lint("<div><p>hi</p></div>", issues, 16);
    assert(find_issue(issues, count, "empty-block-element") == NULL);

    /* ── missing-lang ──────────────────────────────────── */
    count = html_lint("<html><body><p>hi</p></body></html>", issues, 16);
    issue = find_issue(issues, count, "missing-lang");
    assert(issue != NULL);
    assert(issue->severity == LINT_SEVERITY_WARNING);

    count = html_lint("<html lang='en'><body><p>hi</p></body></html>", issues, 16);
    assert(find_issue(issues, count, "missing-lang") == NULL);

    return 0;
}
