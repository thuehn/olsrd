#include "tc_set.c"
#include "lq_plugin_default_ffeth.c"
struct olsrd_config conf = {.ip_version = AF_INET, .ipsize = 4, .lq_level = 2};
struct olsrd_config *olsr_cnf = &conf;
void *olsr_cookie_malloc(struct olsr_cookie_info *ci) {
  return calloc(1, sizeof(struct tc_edge_entry) + sizeof(struct default_lq_ffeth));
}
bool olsr_validate_address(const union olsr_ip_addr *a) { return true; }
int main(void) {
  struct lq_handler lq = {.calc_tc_cost = default_lq_calc_cost_ffeth,
                          .deserialize_tc_lq = default_lq_deserialize_tc_lq_pair_ffeth};
  active_lq_handler = &lq;
  struct tc_entry tc = {0};
  union olsr_ip_addr peer = {0};
  olsrd_avl_init(&tc_tree, olsrd_avl_comp_ipv4);
  olsrd_avl_init(&tc.edge_tree, olsrd_avl_comp_ipv4);
  struct default_lq_ffeth sample = {254, 254};
  unsigned char row[8] = {10, 0, 0, 2};
  default_lq_serialize_tc_lq_pair_ffeth(row + 4, &sample);
  for (int i = 1; i <= 5; i++) {
    if (i == 4 || i == 5) {
      sample.valueLq = i == 4 ? 0 : 254;
      default_lq_serialize_tc_lq_pair_ffeth(row + 4, &sample);
    }
    const unsigned char *p = row;
    int change = olsr_tc_update_edge(&tc, i, &p, &peer);
    struct tc_edge_entry *e = olsr_lookup_tc_edge(&tc, &peer);
    if (!e || p != row + sizeof(row))
      return 1;
    printf("TC #%d LQ=%u/%u stored=%u expected=%u changed=%d\n", i, sample.valueLq, sample.valueNlq, e->cost,
           olsr_calc_tc_cost(e), change);
    if (e->ansn != i || e->cost != (i == 4 ? LINK_COST_BROKEN : 1024) || change != (i == 1 || i >= 4))
      return 1;
  }
  return 0;
}
