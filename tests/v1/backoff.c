#define main test_tc
#define olsr_change_myself_tc original_myself
#include "tc.c"
#undef olsr_change_myself_tc
#undef main
void olsr_change_myself_tc(void) {}
#include "olsr_spf.c"
#include "olsr.c"
struct neighbor_entry neighbortable[HASHSIZE];
static struct timer_entry timer;
struct timer_entry *olsr_start_timer(unsigned int ms, uint8_t jitter, bool periodic, timer_cb_func cb,
                                     void *ctx, struct olsr_cookie_info *cookie) {
  if (ms != 1000 || jitter != 5 || periodic)
    abort();
  timer.timer_cb = cb;
  timer.timer_cb_context = ctx;
  return &timer;
}
static unsigned runs;
unsigned int olsr_bump_routingtree_version(void) { return ++runs; }
void olsr_calculate_mpr(void) { abort(); }
void olsr_calculate_lq_mpr(void) { abort(); }
void olsr_insert_rt_path(struct rt_path *p, struct tc_entry *t, struct link_entry *l) { abort(); }
void olsr_update_rt_path(struct rt_path *p, struct tc_entry *t, struct link_entry *l) { abort(); }
void olsr_trigger_gatewayloss_check(void) {}
void olsr_update_kernel_routes(void) {}
void olsr_update_rib_routes(void) {}
static struct link_entry *direct;
static struct interface_olsr iface;
struct link_entry *get_best_link_to_neighbor(const union olsr_ip_addr *a) { return direct; }
int lookup_link_status(const struct link_entry *l) { return SYM_LINK; }
struct interface_olsr *if_ifwithaddr(const union olsr_ip_addr *a) { return &iface; }
struct interface_olsr *if_ifwithname(const char *n) { abort(); }
int main(void) {
  for (int i = 0; i < HASHSIZE; ++i)
    neighbortable[i].next = &neighbortable[i];
  struct tc_entry root = {0};
  tc_myself = &root;
  olsrd_avl_init(&tc_tree, olsrd_avl_comp_ipv4);
  struct lq_handler lq = {.calc_tc_cost = default_lq_calc_cost_ffeth,
                          .copy_link_lq_into_tc = default_lq_copy_link2tc_ffeth};
  active_lq_handler = &lq;
  struct tc_entry peer = {0};
  root.addr.v4.s_addr = htonl(0x0a000001);
  peer.addr.v4.s_addr = htonl(0x0a000002);
  for (int i = 0; i < 2; ++i) {
    struct tc_entry *v = i ? &peer : &root;
    v->vertex_node.key = &v->addr;
    olsrd_avl_insert(&tc_tree, &v->vertex_node, OLSRD_AVL_DUP_NO);
    olsrd_avl_init(&v->edge_tree, olsrd_avl_comp_ipv4);
  }
  struct tc_edge_entry *reverse = olsr_add_tc_edge_entry(&peer, &root.addr, 1);
  *(struct default_lq_ffeth *)reverse->linkquality = (struct default_lq_ffeth){254, 254};
  olsr_calc_tc_edge_entry_etx(reverse);
  struct neighbor_entry sym = {.neighbor_main_addr = peer.addr, .status = SYM, .next = &neighbortable[0]};
  neighbortable[0].next = &sym;
  direct = calloc(1, sizeof(*direct) + sizeof(struct default_lq_ffeth_hello));
  if (!direct)
    return 1;
  ((struct default_lq_ffeth_hello *)direct->linkquality)->smoothed_lq = (struct default_lq_ffeth){254, 254};
  direct->linkcost = 1024;
  direct->inter = &iface;
  changes_topology = true;
  olsr_process_changes();
  if (!reverse->edge_inv)
    return 1;
  printf("initial local edge=%u peer path=%u\n", reverse->edge_inv->cost, peer.path_cost);
  if (peer.path_cost != 1024)
    return 1;
  if (!timer.timer_cb || !spf_backoff_timer || runs != 1)
    return 1;
  changes_hna = true;
  olsr_process_changes();
  changes_hna = true;
  olsr_process_changes();
  printf("during backoff runs=%u pending HNA=%d\n", runs, changes_hna);
  timer.timer_cb(timer.timer_cb_context);
  olsr_process_changes();
  printf("after expiry runs=%u pending HNA=%d\n", runs, changes_hna);
  if (runs != 2 || changes_hna)
    return 1;
  timer.timer_cb(timer.timer_cb_context);
  if (runs != 2 || spf_backoff_timer)
    return 1;
  changes_topology = true;
  olsr_process_changes();
  printf("new trigger runs=%u\n", runs);
  printf("second local edge=%u peer path=%u\n", reverse->edge_inv->cost, peer.path_cost);
  if (runs != 3 || peer.path_cost != 1024)
    return 1;
  olsr_calculate_routing_table(false);
  olsr_calculate_routing_table(true);
  timer.timer_cb(timer.timer_cb_context);
  return runs == 4 && !spf_backoff_timer ? 0 : 1;
}
void clear_console(void) { abort(); }
void olsr_cookie_free(struct olsr_cookie_info *c, void *v) { free(v); }
void olsr_print_mid_set(void) { abort(); }
const char olsrd_version[] = "test";
