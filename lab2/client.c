/*
 * Lab 2: Chat Client
 * Connects to the chat server, sends text messages and files.
 *
 * Usage: ./client <server_ip> <port>
 *
 * Commands:
 *   /file <path>   — send a file
 *   /quit           — disconnect
 *   <anything else> — send as text message
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include "proto.h"

#define BUF_SIZE 4096

static int send_file(int sock, const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); return -1; }

    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);

    if (sz < 0 || sz > MAX_PAYLOAD - 256) {
        fprintf(stderr, "File too large\n");
        fclose(f);
        return -1;
    }

    /* Extract filename from path */
    const char *name = strrchr(path, '/');
    name = name ? name + 1 : path;
    uint16_t nlen = (uint16_t)strlen(name);

    uint32_t total = 2 + nlen + (uint32_t)sz;
    char *buf = malloc(total);
    if (!buf) { fclose(f); return -1; }

    /* Pack: [name_len:2][name][file_data] */
    *(uint16_t *)buf = htons(nlen);
    memcpy(buf + 2, name, nlen);
    if (fread(buf + 2 + nlen, 1, (size_t)sz, f) != (size_t)sz) {
        perror("fread");
        free(buf);
        fclose(f);
        return -1;
    }
    fclose(f);

    int rc = send_msg(sock, MSG_FILE, buf, total);
    free(buf);

    if (rc == 0)
        printf("Sent file: %s (%ld bytes)\n", name, sz);
    return rc;
}

static void receive_file(const char *payload, uint32_t len)
{
    if (len < 2) return;
    uint16_t nlen = ntohs(*(uint16_t *)payload);
    if ((uint32_t)(nlen + 2) > len) return;

    char name[256];
    int copy = nlen < 255 ? nlen : 255;
    memcpy(name, payload + 2, copy);
    name[copy] = '\0';

    uint32_t fsize = len - 2 - nlen;

    /* Save to current directory with "recv_" prefix */
    char outname[300];
    snprintf(outname, sizeof(outname), "recv_%s", name);

    FILE *f = fopen(outname, "wb");
    if (!f) { perror(outname); return; }
    fwrite(payload + 2 + nlen, 1, fsize, f);
    fclose(f);

    printf("Received file: %s (%u bytes) -> saved as %s\n", name, fsize, outname);
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <server_ip> <port>\n", argv[0]);
        return 1;
    }

    const char *host = argv[1];
    int port = atoi(argv[2]);
    if (port <= 0 || port > 65535) {
        fprintf(stderr, "Invalid port: %s\n", argv[2]);
        return 1;
    }

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) { perror("socket"); return 1; }

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(port);
    if (inet_pton(AF_INET, host, &addr.sin_addr) != 1) {
        fprintf(stderr, "Invalid address: %s\n", host);
        close(sock);
        return 1;
    }

    if (connect(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("connect");
        close(sock);
        return 1;
    }

    printf("Connected to %s:%d\n", host, port);
    printf("Commands: /file <path>, /quit\n\n");

    char line[BUF_SIZE];

    for (;;) {
        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(STDIN_FILENO, &fds);
        FD_SET(sock, &fds);
        int maxfd = sock > STDIN_FILENO ? sock : STDIN_FILENO;

        if (select(maxfd + 1, &fds, NULL, NULL, NULL) < 0) {
            if (errno == EINTR) continue;
            perror("select");
            break;
        }

        /* Incoming message from server */
        if (FD_ISSET(sock, &fds)) {
            msg_hdr_t hdr;
            if (read_all(sock, &hdr, sizeof(hdr)) < 0) {
                printf("Server disconnected.\n");
                break;
            }

            uint32_t len = ntohl(hdr.length);
            if (len > MAX_PAYLOAD) {
                fprintf(stderr, "Message too large\n");
                break;
            }

            char *payload = len > 0 ? malloc(len) : NULL;
            if (len > 0 && (!payload || read_all(sock, payload, len) < 0)) {
                free(payload);
                printf("Server disconnected.\n");
                break;
            }

            if (hdr.type == MSG_TEXT) {
                printf(">> %.*s\n", (int)len, payload);
            } else if (hdr.type == MSG_FILE) {
                receive_file(payload, len);
            }
            free(payload);
        }

        /* User input */
        if (FD_ISSET(STDIN_FILENO, &fds)) {
            if (!fgets(line, sizeof(line), stdin)) break;

            /* Remove trailing newline */
            size_t l = strlen(line);
            if (l > 0 && line[l - 1] == '\n') line[--l] = '\0';
            if (l == 0) continue;

            if (strcmp(line, "/quit") == 0) break;

            if (strncmp(line, "/file ", 6) == 0) {
                char *path = line + 6;
                while (*path == ' ') path++;
                if (*path) send_file(sock, path);
            } else {
                if (send_msg(sock, MSG_TEXT, line, (uint32_t)l) < 0) {
                    printf("Send failed.\n");
                    break;
                }
            }
        }
    }

    close(sock);
    printf("Disconnected.\n");
    return 0;
}
