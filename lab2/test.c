/*
 * Lab 2 tests: server port check, message exchange, file transfer.
 * Starts server via fork/exec, connects raw TCP clients to test protocol.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include "proto.h"

#define PORT 9873

static int pass = 0, fail = 0;

#define ASSERT(cond, msg) do { \
    if (cond) { pass++; printf("  PASS: %s\n", msg); } \
    else      { fail++; printf("  FAIL: %s\n", msg); } \
} while (0)

static pid_t server_pid = 0;

static void cleanup(void)
{
    if (server_pid > 0) { kill(server_pid, SIGTERM); waitpid(server_pid, NULL, 0); }
}

/* Start server as child process */
static pid_t start_server(int port)
{
    pid_t pid = fork();
    if (pid == 0) {
        char ps[16];
        snprintf(ps, sizeof(ps), "%d", port);
        /* Redirect stdout/stderr to /dev/null */
        freopen("/dev/null", "w", stdout);
        freopen("/dev/null", "w", stderr);
        execl("./server", "./server", ps, NULL);
        _exit(1);
    }
    return pid;
}

/* Connect to server, returns fd or -1 */
static int connect_to(int port)
{
    int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) return -1;

    struct sockaddr_in addr = {0};
    addr.sin_family      = AF_INET;
    addr.sin_port        = htons(port);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    if (connect(s, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        close(s);
        return -1;
    }
    return s;
}

/* Receive one protocol message. Returns 0 on success. */
static int recv_msg(int fd, uint8_t *type, char *buf, uint32_t *len, int timeout_ms)
{
    struct timeval tv = {timeout_ms / 1000, (timeout_ms % 1000) * 1000};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    msg_hdr_t hdr;
    if (read_all(fd, &hdr, sizeof(hdr)) < 0) return -1;

    *type = hdr.type;
    *len  = ntohl(hdr.length);
    if (*len > MAX_PAYLOAD) return -1;

    if (*len > 0) {
        if (read_all(fd, buf, *len) < 0) return -1;
        buf[*len] = '\0';
    }
    return 0;
}

/* --- Tests -------------------------------------------------------------- */

static void test_port_check(void)
{
    printf("[port check]\n");

    /* Start first server */
    pid_t s1 = start_server(PORT);
    usleep(300000);

    /* Try to start second server on same port — should fail */
    int pipefd[2];
    pipe(pipefd);

    pid_t s2 = fork();
    if (s2 == 0) {
        close(pipefd[0]);
        dup2(pipefd[1], STDERR_FILENO);
        dup2(pipefd[1], STDOUT_FILENO);
        close(pipefd[1]);
        char ps[16];
        snprintf(ps, sizeof(ps), "%d", PORT);
        execl("./server", "./server", ps, NULL);
        _exit(1);
    }
    close(pipefd[1]);

    char buf[1024] = {0};
    read(pipefd[0], buf, sizeof(buf) - 1);
    close(pipefd[0]);

    int status;
    waitpid(s2, &status, 0);

    ASSERT(WIFEXITED(status) && WEXITSTATUS(status) != 0,
           "second server exits with error");
    ASSERT(strstr(buf, "already in use") != NULL,
           "reports port already in use");

    kill(s1, SIGTERM);
    waitpid(s1, NULL, 0);
}

static void test_message_exchange(void)
{
    printf("\n[message exchange]\n");

    server_pid = start_server(PORT);
    usleep(300000);

    /* Connect two clients */
    int cl_a = connect_to(PORT);
    ASSERT(cl_a >= 0, "client A connects");

    int cl_b = connect_to(PORT);
    ASSERT(cl_b >= 0, "client B connects");

    usleep(100000);

    /* Client A sends a text message */
    const char *text = "hello from test";
    ASSERT(send_msg(cl_a, MSG_TEXT, text, (uint32_t)strlen(text)) == 0,
           "client A sends text");

    /* Client B should receive it */
    uint8_t  type;
    char     buf[4096];
    uint32_t len;

    int rc = recv_msg(cl_b, &type, buf, &len, 2000);
    ASSERT(rc == 0,              "client B receives message");
    ASSERT(type == MSG_TEXT,     "message type is TEXT");
    ASSERT(strstr(buf, "hello from test") != NULL,
           "message content matches");

    /* Client A should NOT receive its own message */
    rc = recv_msg(cl_a, &type, buf, &len, 500);
    ASSERT(rc != 0, "sender does not receive own message");

    close(cl_a);
    close(cl_b);

    kill(server_pid, SIGTERM);
    waitpid(server_pid, NULL, 0);
    server_pid = 0;
    usleep(100000);
}

static void test_file_transfer(void)
{
    printf("\n[file transfer]\n");

    server_pid = start_server(PORT);
    usleep(300000);

    int cl_a = connect_to(PORT);
    int cl_b = connect_to(PORT);
    ASSERT(cl_a >= 0 && cl_b >= 0, "both clients connect");

    usleep(100000);

    /* Build file message: [name_len:2][name][data] */
    const char *fname = "test.bin";
    const char *fdata = "file content 12345";
    uint16_t nlen  = (uint16_t)strlen(fname);
    uint32_t dlen  = (uint32_t)strlen(fdata);
    uint32_t total = 2 + nlen + dlen;

    char payload[4096];
    *(uint16_t *)payload = htons(nlen);
    memcpy(payload + 2, fname, nlen);
    memcpy(payload + 2 + nlen, fdata, dlen);

    ASSERT(send_msg(cl_a, MSG_FILE, payload, total) == 0,
           "client A sends file");

    /* Client B receives */
    uint8_t  type;
    char     buf[4096];
    uint32_t len;

    int rc = recv_msg(cl_b, &type, buf, &len, 2000);
    ASSERT(rc == 0,           "client B receives file msg");
    ASSERT(type == MSG_FILE,  "message type is FILE");
    ASSERT(len == total,      "payload length matches");

    /* Verify name */
    uint16_t recv_nlen = ntohs(*(uint16_t *)buf);
    ASSERT(recv_nlen == nlen, "filename length matches");
    ASSERT(memcmp(buf + 2, fname, nlen) == 0, "filename matches");

    /* Verify data */
    ASSERT(memcmp(buf + 2 + nlen, fdata, dlen) == 0, "file data matches");

    close(cl_a);
    close(cl_b);

    kill(server_pid, SIGTERM);
    waitpid(server_pid, NULL, 0);
    server_pid = 0;
    usleep(100000);
}

static void test_broadcast(void)
{
    printf("\n[broadcast to multiple clients]\n");

    server_pid = start_server(PORT);
    usleep(300000);

    int cl_a = connect_to(PORT);
    int cl_b = connect_to(PORT);
    int cl_c = connect_to(PORT);
    ASSERT(cl_a >= 0 && cl_b >= 0 && cl_c >= 0, "three clients connect");

    usleep(100000);

    /* A sends, B and C should both receive */
    const char *text = "broadcast test";
    send_msg(cl_a, MSG_TEXT, text, (uint32_t)strlen(text));

    uint8_t type;
    char buf[4096];
    uint32_t len;

    int rc_b = recv_msg(cl_b, &type, buf, &len, 2000);
    ASSERT(rc_b == 0 && strstr(buf, "broadcast test"),
           "client B receives broadcast");

    int rc_c = recv_msg(cl_c, &type, buf, &len, 2000);
    ASSERT(rc_c == 0 && strstr(buf, "broadcast test"),
           "client C receives broadcast");

    close(cl_a);
    close(cl_b);
    close(cl_c);

    kill(server_pid, SIGTERM);
    waitpid(server_pid, NULL, 0);
    server_pid = 0;
}

int main(void)
{
    atexit(cleanup);
    signal(SIGPIPE, SIG_IGN);

    printf("=== Lab 2 Tests ===\n\n");

    test_port_check();
    test_message_exchange();
    test_file_transfer();
    test_broadcast();

    printf("\nResults: %d passed, %d failed\n", pass, fail);
    return fail > 0 ? 1 : 0;
}
