/*
 * Lab 2: Chat Server
 * Multi-client TCP chat server with file transfer.
 * Uses select() for multiplexing.
 *
 * Usage: ./server <port>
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

#define MAX_CLIENTS 64

typedef struct {
    int  fd;
    char addr[INET_ADDRSTRLEN];
    int  port;
} client_t;

static client_t clients[MAX_CLIENTS];
static int      nclients = 0;

static void remove_client(int idx)
{
    printf("[server] %s:%d disconnected\n", clients[idx].addr, clients[idx].port);
    close(clients[idx].fd);
    clients[idx] = clients[--nclients];
}

/* Forward a raw message (header + payload) to all clients except sender */
static void broadcast(int sender_fd, uint8_t type,
                      const void *payload, uint32_t len)
{
    for (int i = 0; i < nclients; i++) {
        if (clients[i].fd == sender_fd) continue;
        if (send_msg(clients[i].fd, type, payload, len) < 0) {
            remove_client(i);
            i--;
        }
    }
}

/* Check if a port is available */
static int check_port(int port)
{
    int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) return 0;

    struct sockaddr_in addr = {0};
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port        = htons(port);

    int ok = (bind(s, (struct sockaddr *)&addr, sizeof(addr)) == 0);
    close(s);
    return ok;
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <port>\n", argv[0]);
        return 1;
    }

    int port = atoi(argv[1]);
    if (port <= 0 || port > 65535) {
        fprintf(stderr, "Invalid port: %s\n", argv[1]);
        return 1;
    }

    /* Check port availability before creating the real socket */
    if (!check_port(port)) {
        fprintf(stderr, "Port %d is already in use.\n", port);
        return 1;
    }

    int srv = socket(AF_INET, SOCK_STREAM, 0);
    if (srv < 0) { perror("socket"); return 1; }

    int opt = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr = {0};
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port        = htons(port);

    if (bind(srv, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind");
        close(srv);
        return 1;
    }

    if (listen(srv, 16) < 0) {
        perror("listen");
        close(srv);
        return 1;
    }

    printf("[server] Listening on port %d\n", port);

    for (;;) {
        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(srv, &fds);
        int maxfd = srv;

        for (int i = 0; i < nclients; i++) {
            FD_SET(clients[i].fd, &fds);
            if (clients[i].fd > maxfd) maxfd = clients[i].fd;
        }

        if (select(maxfd + 1, &fds, NULL, NULL, NULL) < 0) {
            if (errno == EINTR) continue;
            perror("select");
            break;
        }

        /* New connection */
        if (FD_ISSET(srv, &fds)) {
            struct sockaddr_in peer;
            socklen_t plen = sizeof(peer);
            int cfd = accept(srv, (struct sockaddr *)&peer, &plen);
            if (cfd < 0) { perror("accept"); continue; }

            if (nclients >= MAX_CLIENTS) {
                fprintf(stderr, "[server] Max clients reached, rejecting\n");
                close(cfd);
            } else {
                clients[nclients].fd   = cfd;
                clients[nclients].port = ntohs(peer.sin_port);
                inet_ntop(AF_INET, &peer.sin_addr,
                          clients[nclients].addr, sizeof(clients[nclients].addr));
                printf("[server] %s:%d connected (%d clients)\n",
                       clients[nclients].addr, clients[nclients].port,
                       nclients + 1);
                nclients++;
            }
        }

        /* Data from clients */
        for (int i = 0; i < nclients; i++) {
            if (!FD_ISSET(clients[i].fd, &fds)) continue;

            msg_hdr_t hdr;
            if (read_all(clients[i].fd, &hdr, sizeof(hdr)) < 0) {
                remove_client(i); i--; continue;
            }

            uint32_t len = ntohl(hdr.length);
            if (len > MAX_PAYLOAD) {
                fprintf(stderr, "[server] Payload too large from %s:%d\n",
                        clients[i].addr, clients[i].port);
                remove_client(i); i--; continue;
            }

            char *payload = NULL;
            if (len > 0) {
                payload = malloc(len);
                if (!payload || read_all(clients[i].fd, payload, len) < 0) {
                    free(payload);
                    remove_client(i); i--; continue;
                }
            }

            if (hdr.type == MSG_TEXT) {
                printf("[%s:%d] %.*s\n", clients[i].addr, clients[i].port,
                       (int)len, payload);
            } else if (hdr.type == MSG_FILE) {
                if (len >= 2) {
                    uint16_t nlen = ntohs(*(uint16_t *)payload);
                    if (nlen + 2 <= len) {
                        printf("[%s:%d] sent file: %.*s (%u bytes)\n",
                               clients[i].addr, clients[i].port,
                               nlen, payload + 2, len - 2 - nlen);
                    }
                }
            }

            broadcast(clients[i].fd, hdr.type, payload, len);
            free(payload);
        }
    }

    close(srv);
    return 0;
}
