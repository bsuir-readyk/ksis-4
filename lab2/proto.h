/*
 * Lab 2: Chat protocol definitions
 *
 * Wire format: [type:1][payload_len:4 big-endian][payload:N]
 *
 * MSG  (1): payload = UTF-8 text
 * FILE (2): payload = [name_len:2 big-endian][name][file data]
 */

#ifndef PROTO_H
#define PROTO_H

#include <stdint.h>
#include <string.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <errno.h>

#define MSG_TEXT 1
#define MSG_FILE 2

#define MAX_PAYLOAD (10 * 1024 * 1024)  /* 10 MB */
#define MAX_NICK    32

#pragma pack(push, 1)
typedef struct {
    uint8_t  type;
    uint32_t length;   /* network byte order */
} msg_hdr_t;
#pragma pack(pop)

/* Read exactly n bytes; returns 0 on success, -1 on error/disconnect */
static inline int read_all(int fd, void *buf, size_t n)
{
    size_t done = 0;
    while (done < n) {
        ssize_t r = read(fd, (char *)buf + done, n - done);
        if (r <= 0) return -1;
        done += (size_t)r;
    }
    return 0;
}

/* Write exactly n bytes */
static inline int write_all(int fd, const void *buf, size_t n)
{
    size_t done = 0;
    while (done < n) {
        ssize_t w = write(fd, (const char *)buf + done, n - done);
        if (w <= 0) return -1;
        done += (size_t)w;
    }
    return 0;
}

/* Send a message */
static inline int send_msg(int fd, uint8_t type, const void *data, uint32_t len)
{
    msg_hdr_t hdr;
    hdr.type   = type;
    hdr.length = htonl(len);
    if (write_all(fd, &hdr, sizeof(hdr)) < 0) return -1;
    if (len > 0 && write_all(fd, data, len) < 0) return -1;
    return 0;
}

#endif
