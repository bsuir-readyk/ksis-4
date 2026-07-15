/*
 * Lab 1: Local Network Scanner
 * Scans the local network, displays MAC address and hostname for each host.
 * Handles multiple network interfaces.
 *
 * macOS: ./scanner (unprivileged ICMP works)
 * Linux: sudo ./scanner (raw sockets require root)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <net/if.h>
#include <ifaddrs.h>
#include <netdb.h>

#ifdef __APPLE__
#include <sys/sysctl.h>
#include <net/if_dl.h>
#include <net/route.h>
#include <netinet/if_ether.h>
#else
#include <linux/if_packet.h>
#include <net/ethernet.h>
#include <netinet/ip_icmp.h>
#endif

#define MAX_IFACES   16
#define MAX_HOSTS    4096
#define ICMP_ECHO_REQ 8

/* Portable ICMP echo packet */
typedef struct {
    uint8_t  type;
    uint8_t  code;
    uint16_t checksum;
    uint16_t id;
    uint16_t seq;
} icmp_echo_t;

typedef struct {
    char           name[IFNAMSIZ];
    struct in_addr ip;
    struct in_addr mask;
    unsigned char  mac[6];
    int            has_mac;
} iface_t;

typedef struct {
    struct in_addr ip;
    unsigned char  mac[6];
    char           hostname[NI_MAXHOST];
} host_t;

/* --- Checksum ----------------------------------------------------------- */

static uint16_t checksum(void *data, int len)
{
    uint32_t sum = 0;
    uint16_t *p = data;
    while (len > 1) { sum += *p++; len -= 2; }
    if (len == 1) sum += *(uint8_t *)p;
    sum = (sum >> 16) + (sum & 0xffff);
    sum += (sum >> 16);
    return (uint16_t)~sum;
}

/* --- Interface enumeration ---------------------------------------------- */

static int get_interfaces(iface_t *out, int max)
{
    struct ifaddrs *addrs, *ifa;
    int n = 0;

    if (getifaddrs(&addrs) < 0) { perror("getifaddrs"); return 0; }

    /* Collect IPv4 interfaces */
    for (ifa = addrs; ifa && n < max; ifa = ifa->ifa_next) {
        if (!ifa->ifa_addr || ifa->ifa_addr->sa_family != AF_INET) continue;
        if (ifa->ifa_flags & IFF_LOOPBACK) continue;
        if (!(ifa->ifa_flags & IFF_UP))    continue;

        struct sockaddr_in *sin  = (struct sockaddr_in *)ifa->ifa_addr;
        struct sockaddr_in *mask = (struct sockaddr_in *)ifa->ifa_netmask;

        strncpy(out[n].name, ifa->ifa_name, IFNAMSIZ - 1);
        out[n].ip      = sin->sin_addr;
        out[n].mask    = mask->sin_addr;
        out[n].has_mac = 0;
        memset(out[n].mac, 0, 6);
        n++;
    }

    /* Find MAC addresses from link-layer entries */
    for (ifa = addrs; ifa; ifa = ifa->ifa_next) {
        if (!ifa->ifa_addr) continue;
#ifdef __APPLE__
        if (ifa->ifa_addr->sa_family != AF_LINK) continue;
        struct sockaddr_dl *sdl = (struct sockaddr_dl *)ifa->ifa_addr;
        if (sdl->sdl_alen != 6) continue;
        for (int i = 0; i < n; i++) {
            if (strcmp(out[i].name, ifa->ifa_name) == 0) {
                memcpy(out[i].mac, LLADDR(sdl), 6);
                out[i].has_mac = 1; break;
            }
        }
#else
        if (ifa->ifa_addr->sa_family != AF_PACKET) continue;
        struct sockaddr_ll *sll = (struct sockaddr_ll *)ifa->ifa_addr;
        if (sll->sll_halen != 6) continue;
        for (int i = 0; i < n; i++) {
            if (strcmp(out[i].name, ifa->ifa_name) == 0) {
                memcpy(out[i].mac, sll->sll_addr, 6);
                out[i].has_mac = 1; break;
            }
        }
#endif
    }

    freeifaddrs(addrs);
    return n;
}

/* --- ICMP ping sweep ---------------------------------------------------- */

static void ping_sweep(iface_t *iface)
{
    uint32_t net = ntohl(iface->ip.s_addr & iface->mask.s_addr);
    uint32_t bcast = net | ~ntohl(iface->mask.s_addr);
    uint32_t count = bcast - net - 1;

    if (count == 0) return;
    if (count > MAX_HOSTS) {
        printf("  Subnet has %u hosts, scanning first %d\n", count, MAX_HOSTS);
        bcast = net + MAX_HOSTS + 1;
        count = MAX_HOSTS;
    }

#ifdef __APPLE__
    int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_ICMP);   /* unprivileged */
#else
    int sock = socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);
#endif
    if (sock < 0) {
        perror("  socket(ICMP)");
        printf("  (try running with sudo on Linux)\n");
        return;
    }

    printf("  Sending %u ICMP echo requests...\n", count);

    uint16_t pid = (uint16_t)(getpid() & 0xffff);
    uint16_t seq = 0;

    for (uint32_t addr = net + 1; addr < bcast; addr++) {
        icmp_echo_t pkt;
        memset(&pkt, 0, sizeof(pkt));
        pkt.type = ICMP_ECHO_REQ;
        pkt.id   = htons(pid);
        pkt.seq  = htons(seq++);
        pkt.checksum = checksum(&pkt, sizeof(pkt));

        struct sockaddr_in dest = {0};
        dest.sin_family      = AF_INET;
        dest.sin_addr.s_addr = htonl(addr);

        sendto(sock, &pkt, sizeof(pkt), 0,
               (struct sockaddr *)&dest, sizeof(dest));
    }

    close(sock);

    /* Wait for ARP replies to arrive */
    printf("  Waiting for responses...\n");
    usleep(800000);
}

/* --- ARP table reading -------------------------------------------------- */

#ifdef __APPLE__

#define SA_ROUND(len) \
    ((len) > 0 ? (1 + (((len) - 1) | (sizeof(long) - 1))) : sizeof(long))

static int read_arp_table(host_t *out, int max)
{
    int mib[6] = {CTL_NET, PF_ROUTE, 0, AF_INET, NET_RT_FLAGS, RTF_LLINFO};
    size_t len;
    int n = 0;

    if (sysctl(mib, 6, NULL, &len, NULL, 0) < 0 || len == 0) return 0;

    char *buf = malloc(len);
    if (!buf) return 0;
    if (sysctl(mib, 6, buf, &len, NULL, 0) < 0) { free(buf); return 0; }

    for (char *ptr = buf; ptr < buf + len && n < max; ) {
        struct rt_msghdr *rtm = (struct rt_msghdr *)ptr;
        if (rtm->rtm_msglen == 0) break;

        struct sockaddr_in *sin = (struct sockaddr_in *)(rtm + 1);
        struct sockaddr_dl *sdl = (struct sockaddr_dl *)
            ((char *)sin + SA_ROUND(sin->sin_len));

        if (sdl->sdl_alen == 6) {
            out[n].ip = sin->sin_addr;
            memcpy(out[n].mac, LLADDR(sdl), 6);
            out[n].hostname[0] = '\0';
            n++;
        }
        ptr += rtm->rtm_msglen;
    }

    free(buf);
    return n;
}

#else /* Linux */

static int read_arp_table(host_t *out, int max)
{
    FILE *f = fopen("/proc/net/arp", "r");
    if (!f) { perror("/proc/net/arp"); return 0; }

    char line[256];
    int n = 0;
    fgets(line, sizeof(line), f);   /* skip header */

    while (fgets(line, sizeof(line), f) && n < max) {
        char ip_s[32], mac_s[32], mask_s[32], dev[32];
        int type, flags;
        if (sscanf(line, "%31s 0x%x 0x%x %31s %31s %31s",
                   ip_s, &type, &flags, mac_s, mask_s, dev) < 4)
            continue;
        if (flags == 0) continue;   /* incomplete entry */

        unsigned m[6];
        if (sscanf(mac_s, "%x:%x:%x:%x:%x:%x",
                   &m[0],&m[1],&m[2],&m[3],&m[4],&m[5]) != 6)
            continue;

        inet_aton(ip_s, &out[n].ip);
        for (int i = 0; i < 6; i++) out[n].mac[i] = (unsigned char)m[i];
        out[n].hostname[0] = '\0';
        n++;
    }

    fclose(f);
    return n;
}

#endif

/* --- Hostname resolution ------------------------------------------------ */

static void resolve_host(host_t *h)
{
    struct sockaddr_in sa = {0};
    sa.sin_family = AF_INET;
    sa.sin_addr   = h->ip;
    if (getnameinfo((struct sockaddr *)&sa, sizeof(sa),
                    h->hostname, sizeof(h->hostname),
                    NULL, 0, NI_NAMEREQD) != 0)
        strcpy(h->hostname, "-");
}

/* --- Helpers ------------------------------------------------------------ */

static void print_mac(const unsigned char *m)
{
    printf("%02x:%02x:%02x:%02x:%02x:%02x", m[0],m[1],m[2],m[3],m[4],m[5]);
}

static int popcount32(uint32_t x)
{
    int c = 0;
    while (x) { c += x & 1; x >>= 1; }
    return c;
}

/* --- Main --------------------------------------------------------------- */

int main(void)
{
    iface_t ifaces[MAX_IFACES];
    host_t  hosts[MAX_HOSTS];

    printf("=== Local Network Scanner ===\n\n");

    int niface = get_interfaces(ifaces, MAX_IFACES);
    if (niface == 0) {
        fprintf(stderr, "No active network interfaces found.\n");
        return 1;
    }

    /* Show local interfaces */
    printf("--- Local Interfaces ---\n\n");
    for (int i = 0; i < niface; i++) {
        printf("  %s\n", ifaces[i].name);
        printf("    IP:   %s\n", inet_ntoa(ifaces[i].ip));

        struct in_addr net;
        net.s_addr = ifaces[i].ip.s_addr & ifaces[i].mask.s_addr;
        int prefix  = popcount32(ntohl(ifaces[i].mask.s_addr));
        printf("    Net:  %s/%d\n", inet_ntoa(net), prefix);

        if (ifaces[i].has_mac) {
            printf("    MAC:  ");
            print_mac(ifaces[i].mac);
            printf("\n");
        }
        printf("\n");
    }

    /* Ping sweep each subnet */
    for (int i = 0; i < niface; i++) {
        printf("--- Scanning %s ---\n", ifaces[i].name);
        ping_sweep(&ifaces[i]);
        printf("\n");
    }

    /* Read ARP table */
    int nhosts = read_arp_table(hosts, MAX_HOSTS);

    /* Resolve hostnames and display */
    printf("--- Discovered Hosts (%d) ---\n\n", nhosts);
    printf("  %-16s  %-18s  %s\n", "IP", "MAC", "Hostname");
    printf("  %-16s  %-18s  %s\n", "----", "---", "--------");

    for (int i = 0; i < nhosts; i++) {
        resolve_host(&hosts[i]);
        printf("  %-16s  ", inet_ntoa(hosts[i].ip));
        print_mac(hosts[i].mac);
        printf("  %s\n", hosts[i].hostname);
    }

    printf("\nDone.\n");
    return 0;
}
