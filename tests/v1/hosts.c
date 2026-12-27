#include "nameservice.c"
#include <sys/resource.h>
struct olsrd_config conf = {.ip_version = AF_INET, .ipsize = 4};
struct olsrd_config *olsr_cnf = &conf;
struct mid_address *mid_lookup_aliases(const union olsr_ip_addr *a) { return NULL; }
static struct timer_entry retry;
struct timer_entry *olsr_start_timer(unsigned int ms, uint8_t jitter, bool periodic, timer_cb_func cb,
                                     void *ctx, struct olsr_cookie_info *cookie) {
  return &retry;
}
int main(void) {
  struct rlimit limits;
  struct stat before, after;
  FILE *f;
  for (int i = 0; i < HASHSIZE; i++)
    list_head_init(&name_list[i]);
  strcpy(my_hosts_file, "link");
  if (symlink("hosts.olsr", "link") != 0)
    return 1;
  f = fopen("hosts.olsr", "wx");
  if (!f || fputs("old\n", f) < 0 || fclose(f) || chmod("hosts.olsr", 0640) || stat("hosts.olsr", &before))
    return 2;
  if (getrlimit(RLIMIT_FSIZE, &limits))
    return 3;
  struct rlimit small = limits;
  small.rlim_cur = 8;
  signal(SIGXFSZ, SIG_IGN);
  if (setrlimit(RLIMIT_FSIZE, &small))
    return 4;
  write_hosts_file();
  if (setrlimit(RLIMIT_FSIZE, &limits))
    return 5;
  if (!name_table_changed || write_file_timer != &retry || stat("hosts.olsr", &after) || after.st_size != 4 ||
      before.st_ino != after.st_ino)
    return 6;
  write_file_timer = NULL;
  write_hosts_file();
  if (name_table_changed || stat("hosts.olsr", &after) || before.st_ino == after.st_ino ||
      (after.st_mode & 0777) != 0640 || after.st_size < 50)
    return 7;
  if (lstat("link", &after) || !S_ISLNK(after.st_mode))
    return 8;
  puts("hosts: failed write, retry, symlink and permissions OK");
  return 0;
}
