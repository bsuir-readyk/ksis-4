/*
 * Lab 1 tests: build scanner, run it, verify output.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int pass = 0, fail = 0;

#define ASSERT(cond, msg) do { \
    if (cond) { pass++; printf("  PASS: %s\n", msg); } \
    else      { fail++; printf("  FAIL: %s\n", msg); } \
} while (0)

static int str_contains(const char *hay, const char *needle)
{
    return strstr(hay, needle) != NULL;
}

/* Run a command, capture stdout+stderr into buf. Returns exit code. */
static int run_cmd(const char *cmd, char *buf, size_t bufsz)
{
    buf[0] = '\0';
    FILE *p = popen(cmd, "r");
    if (!p) return -1;

    size_t total = 0;
    while (total < bufsz - 1) {
        size_t n = fread(buf + total, 1, bufsz - 1 - total, p);
        if (n == 0) break;
        total += n;
    }
    buf[total] = '\0';
    int rc = pclose(p);
    return WEXITSTATUS(rc);
}

int main(void)
{
    char out[8192];

    printf("=== Lab 1 Tests ===\n\n");

    /* Build */
    printf("[build]\n");
    int rc = run_cmd("make -C \"$(dirname $0)\" 2>&1 || make 2>&1", out, sizeof(out));
    rc = run_cmd("make 2>&1", out, sizeof(out));
    ASSERT(rc == 0, "make succeeds");
    ASSERT(access("scanner", X_OK) == 0, "scanner binary is executable");

    /* Run scanner */
    printf("\n[run]\n");
    run_cmd("./scanner 2>&1", out, sizeof(out));

    ASSERT(str_contains(out, "Local Network Scanner"),  "prints banner");
    ASSERT(str_contains(out, "Local Interfaces"),        "shows interfaces section");
    ASSERT(str_contains(out, "Discovered Hosts"),        "shows hosts section");
    ASSERT(str_contains(out, "IP"),                      "shows IP column");
    ASSERT(str_contains(out, "MAC"),                     "shows MAC column");

    /* Check that at least one IP address was found */
    int found_ip = 0;
    for (char *p = out; *p; p++) {
        int a, b, c, d;
        if (sscanf(p, "%d.%d.%d.%d", &a, &b, &c, &d) == 4 &&
            a > 0 && a < 255 && b >= 0 && b <= 255 &&
            c >= 0 && c <= 255 && d >= 0 && d <= 255) {
            found_ip = 1;
            break;
        }
    }
    ASSERT(found_ip, "found at least one IP address");

    printf("\nResults: %d passed, %d failed\n", pass, fail);
    return fail > 0 ? 1 : 0;
}
