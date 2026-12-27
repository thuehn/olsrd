#include "duplicate_set.c"
#include "lq_plugin_default_ffeth.c"
#define check(ok)                                                                                            \
  do {                                                                                                       \
    if (!(ok)) {                                                                                             \
      fprintf(stderr, "check failed %s at %d\n", #ok, __LINE__);                                             \
      exit(1);                                                                                               \
    }                                                                                                        \
  } while (0)
struct olsrd_config conf = {.ip_version = AF_INET, .ipsize = 4};
struct olsrd_config *olsr_cnf = &conf;
struct list_node link_entry_head;
void olsr_relevant_linkcost_change(void) {}
union olsr_ip_addr *mid_lookup_main_addr(const union olsr_ip_addr *a) { return NULL; }
void *olsr_malloc(size_t size, const char *id) {
  void *p = calloc(1, size);
  check(p);
  return p;
}
static int dupcheck(int ip, unsigned seq) {
  union olsr_message m = {0};
  m.v4.seqno = htons(seq);
  m.v4.originator = htonl(ip);
  return olsr_message_is_duplicate(&m);
}
static void dups(void) {
  olsrd_avl_init(&duplicate_set, olsrd_avl_comp_ipv4);
  int a = dupcheck(1, 100), b = dupcheck(1, 100), c = dupcheck(1, 100);
  printf("initial duplicate decisions %d %d %d\n", a, b, c);
  check(!a && b && c);
  check(!dupcheck(2, 65535));
  check(!dupcheck(2, 0));
  check(dupcheck(2, 0));
  check(!dupcheck(3, 10));
  check(!dupcheck(3, 8202));
#ifdef DUP_SEQNR_DIFF_HIGH_LIMIT
  check(!dupcheck(4, 10));
  for (int i = 0; i < 16; ++i)
    check(dupcheck(4, 8203 + i));
  check(!dupcheck(4, 8219));
#endif
  check(!dupcheck(5, 100));
  check(!dupcheck(5, 101));
  check(!dupcheck(5, 70));
  check(dupcheck(5, 69));
  now_times = UINT32_MAX - 120100;
  check(!dupcheck(6, 10));
  now_times += 1000;
  check(!dupcheck(6, 11));
  uint32_t ip = htonl(6);
  struct dup_entry *e = (struct dup_entry *)olsrd_avl_find(&duplicate_set, &ip);
  check(e);
  printf("time rollover duplicate expiry actual=%u next=%u\n", e->valid_until, now_times + DUPLICATE_VTIME);
  check(e->valid_until == 899 && now_times + DUPLICATE_VTIME == 899);
  now_times = UINT32_MAX - 500;
  check(!dupcheck(6, 12));
  now_times = 2000;
  olsr_cleanup_duplicate_entry(NULL);
  printf("active entry 2501 ms after latest message: present=%d\n", !!olsrd_avl_find(&duplicate_set, &ip));
  check(olsrd_avl_find(&duplicate_set, &ip));
  printf("sequence wrap and window OK\n");
}
static void etx(unsigned received, int ether) {
  struct interface_olsr iface = {.mode = ether ? IF_MODE_ETHER : IF_MODE_MESH};
  struct link_entry *ln = olsr_malloc(sizeof(*ln) + sizeof(struct default_lq_ffeth_hello), "");
  struct default_lq_ffeth_hello *q = (void *)ln->linkquality;
  ln->inter = &iface;
  ln->loss_link_multiplier = LINK_LOSS_MULTIPLIER;
  list_head_init(&link_entry_head);
  list_add_before(&link_entry_head, &ln->link_list);
  default_lq_clear_ffeth_hello(q);
  q->lq.valueNlq = 255;
  for (int sec = 0; sec < 64; sec++) {
    q->total[q->activePtr] = 1;
    q->received[q->activePtr] = 1;
    default_lq_ffeth_timer(NULL);
  }
  unsigned start = ln->linkcost;
  q->total[q->activePtr] = 10;
  q->received[q->activePtr] = received;
  default_lq_ffeth_timer(NULL);
  printf("mode=%s last window=%u/41 perfect=%d LQ=%u cost=%u -> %u\n", ether ? "ether" : "mesh",
         31 + received, q->perfect_eth, q->lq.valueLq, start, ln->linkcost);
  if (ether && received == 1)
    check(q->lq.valueLq < 230 && ln->linkcost > 1024);
  if (ether && received == 7) {
    check(q->perfect_eth && q->lq.valueLq == 255);
    q->lq.valueNlq = 254;
    default_lq_ffeth_handle_lqchange();
    check(ln->linkcost >= 1024);
  }
  if (!ether)
    check(ln->linkcost > 1024);
  if (ether && received == 1) {
    for (int i = 1; i < 32; ++i) {
      q->total[q->activePtr] = 10;
      q->received[q->activePtr] = 1;
      default_lq_ffeth_timer(NULL);
    }
    printf("32 consecutive ticks of 1 in 10, ether LQ=%u smoothed=%u cost=%u\n", q->lq.valueLq,
           q->smoothed_lq.valueLq, ln->linkcost);
    check(ln->linkcost > 1024);
    for (int i = 0; i < 32; ++i) {
      q->total[q->activePtr] = 10;
      q->received[q->activePtr] = 10;
      default_lq_ffeth_timer(NULL);
    }
    check(ln->linkcost == 102);
  }
  if (ether && received == 7) {
    q->lq.valueNlq = 255;
    for (int i = 0; i < 32; ++i) {
      q->total[q->activePtr] = 10;
      q->received[q->activePtr] = 8;
      default_lq_ffeth_timer(NULL);
    }
    check(!q->perfect_eth && ln->linkcost > 1024);
    for (int i = 0; i < 32; ++i) {
      q->total[q->activePtr] = 10;
      q->received[q->activePtr] = 9;
      default_lq_ffeth_timer(NULL);
    }
    check(!q->perfect_eth);
  }
  free(ln);
}
int main(void) {
  dups();
  etx(1, 1);
  etx(7, 1);
  etx(1, 0);
  return 0;
}
