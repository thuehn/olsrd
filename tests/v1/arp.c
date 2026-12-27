#include <stdarg.h>
#define recvfrom fake_recvfrom
#define ioctl fake_ioctl
#define if_indextoname fake_if_indextoname
#include "olsrd_arprefresh.c"
const char git_descriptor[] = "test";
int olsr_printf(int level, const char *fmt, ...) { return 0; }
int remove_olsr_socket(int fd, socket_handler_func p, socket_handler_func im) { abort(); }
static int reads, writes;
ssize_t fake_recvfrom(int fd, void *buf, size_t size, int flags, struct sockaddr *from, socklen_t *len) {
  arprefresh_buf *pkt = buf;
  struct sockaddr_ll *addr = (void *)from;
  if (reads == 17) {
    errno = EAGAIN;
    return -1;
  }
  memset(pkt, 0, sizeof(*pkt));
  addr->sll_ifindex = reads < 15 ? 1 : 2;
  pkt->ip.saddr = htonl(0xc0000201);
  pkt->eth.h_source[5] = ++reads;
  return sizeof(*pkt);
}
char *fake_if_indextoname(unsigned int index, char name[IF_NAMESIZE]) {
  snprintf(name, IF_NAMESIZE, "test%u", index);
  return name;
}
int fake_ioctl(int fd, unsigned long op, ...) {
  va_list args;
  va_start(args, op);
  struct arpreq *req = va_arg(args, struct arpreq *);
  va_end(args);
  if (op != SIOCSARP || req->arp_ha.sa_data[5] != 15 + writes)
    abort();
  if (writes++ == 0) {
    errno = ENODEV;
    return -1;
  }
  return 0;
}
int main(void) {
  arprefresh_sockfd = 42;
  olsr_arp_event(42, NULL, SP_PR_READ);
  if (reads != 16 || writes != 2 || arprefresh_sockfd != 42)
    return 1;
  olsr_arp_event(42, NULL, SP_PR_READ);
  if (reads != 17 || writes != 3)
    return 2;
  arprefresh_sockfd = -1;
  puts("ARP: batch limit, coalescing, interface and error recovery OK");
  return 0;
}
