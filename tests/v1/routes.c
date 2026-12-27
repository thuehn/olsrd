#include <stdarg.h>
#define sendmsg test_sendmsg
#define recvmsg test_recvmsg
#include "linux/kernel_routes_nl.c"
struct olsrd_config conf = {.ip_version = AF_INET, .ipsize = 4};
struct olsrd_config *olsr_cnf = &conf;
const char *if_ifwithindex_name(int idx) { return "test0"; }
const char *olsr_ip_prefix_to_string(const struct olsr_ip_prefix *prefix) { return "192.0.2.0/24"; }
static char last[256];
static bool local_failure;
void olsr_syslog(int level, const char *fmt, ...) {
  va_list args;
  va_start(args, fmt);
  vsnprintf(last, sizeof(last), fmt, args);
  va_end(args);
  errno = EBUSY;
}
ssize_t test_sendmsg(int fd, const struct msghdr *msg, int flags) {
  if (local_failure) {
    errno = EIO;
    return -1;
  }
  return msg->msg_iov->iov_len;
}
ssize_t test_recvmsg(int fd, struct msghdr *msg, int flags) {
  struct nlmsghdr *h = msg->msg_iov->iov_base;
  h->nlmsg_type = NLMSG_ERROR;
  h->nlmsg_len = NLMSG_LENGTH(sizeof(struct nlmsgerr));
  ((struct nlmsgerr *)NLMSG_DATA(h))->error = -ENETUNREACH;
  return h->nlmsg_len;
}
static int add(void) {
  struct olsr_ip_prefix dst = {.prefix_len = 24};
  dst.prefix.v4.s_addr = htonl(0xc0000200);
  return olsr_new_netlink_route(AF_INET, 254, 0, RT_SCOPE_LINK, 1, 2, 3, NULL, NULL, &dst, true, false,
                                false);
}
int main(void) {
  if (add() != ENETUNREACH || !strstr(last, strerror(ENETUNREACH)))
    return 1;
  local_failure = true;
  if (add() != -1 || errno != EIO || !strstr(last, strerror(EIO)))
    return 2;
  puts("routes: kernel response and preserved local errno OK");
  return 0;
}
