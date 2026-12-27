#include "olsrd_info.c"
#include <time.h>
struct olsrd_config conf = {.ip_version = AF_INET, .ipsize = 4};
struct olsrd_config *olsr_cnf = &conf;
uint32_t now_times;
const char olsrd_version[] = "test";
static struct timer_entry t;
struct timer_entry *olsr_start_timer(unsigned int ms, uint8_t jitter, bool periodic, timer_cb_func cb,
                                     void *ctx, struct olsr_cookie_info *cookie) {
  t.timer_cb = cb;
  t.timer_cb_context = ctx;
  return &t;
}
void olsr_stop_timer(struct timer_entry *timer) {}
static socket_handler_func read_cb;
static void *read_data;
static int read_fd;
void add_olsr_socket(int fd, socket_handler_func p, socket_handler_func im, void *data, unsigned int flags) {
  read_cb = im;
  read_data = data;
  read_fd = fd;
}
int remove_olsr_socket(int fd, socket_handler_func p, socket_handler_func im) {
  read_cb = NULL;
  return 1;
}
int main(void) {
  static info_plugin_config_t cfg;
  static info_plugin_functions_t funcs;
  info_plugin_config_init(&cfg, 0);
  config = &cfg;
  functions = &funcs;
  name = "test";
  info_sanitise_config(config);
  for (int j = 0; j < MAX_CLIENTS; j++)
    outbuffer.socket[j] = -1;
  int server = socket(AF_INET, SOCK_STREAM, 0);
  struct sockaddr_in addr = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
  socklen_t len = sizeof(addr);
  if (bind(server, (struct sockaddr *)&addr, len) || getsockname(server, (struct sockaddr *)&addr, &len) ||
      listen(server, 1))
    return 1;
  int client = socket(AF_INET, SOCK_STREAM, 0);
  if (connect(client, (struct sockaddr *)&addr, len))
    return 2;
  alarm(2);
  struct timespec begin, end;
  clock_gettime(CLOCK_MONOTONIC, &begin);
  ipc_action(server, NULL, 0);
  clock_gettime(CLOCK_MONOTONIC, &end);
  printf("accept callback %.3f ms\n",
         (end.tv_sec - begin.tv_sec) * 1e3 + (end.tv_nsec - begin.tv_nsec) * 1e-6);
  if (!read_cb)
    return 4;
  t.timer_cb(t.timer_cb_context);
  char b[1024] = {0};
  int nb = recv(client, b, sizeof(b) - 1, 0);

  if (nb < 1 || !strstr(b, "HTTP/1.1 408"))
    return 3;
  close(client);
  puts("408 OK");
  for (int late = 0; late <= 1; late++) {
    client = socket(AF_INET, SOCK_STREAM, 0);
    if (connect(client, (struct sockaddr *)&addr, len))
      return 5;
    if (late)
      ipc_action(server, NULL, 0);
    if (write(client, "GET /unknown HTTP/1.1\r\n", 23) != 23)
      return 6;
    if (!late)
      ipc_action(server, NULL, 0);
    if (read_cb) {
      fd_set readers;
      FD_ZERO(&readers);
      FD_SET(read_fd, &readers);
      if (select(read_fd + 1, &readers, NULL, NULL, NULL) != 1)
        return 8;
      read_cb(read_fd, read_data, SP_IMM_READ);
    }
    memset(b, 0, sizeof(b));
    int got = recv(client, b, sizeof(b) - 1, 0);

    if (waiting || got < 1 || !strstr(b, "HTTP/1.1 404"))
      return 7;
    close(client);
  }
  close(server);
  puts("immediate and delayed HTTP 404 OK");
  return 0;
}
uint32_t olsr_times(void) { return now_times; }
