#include "process_package.c"
#include "lq_mpr.h"
struct olsrd_config conf = {.ip_version = AF_INET, .ipsize = 4, .lq_level = 2, .mpr_coverage = 1};
struct olsrd_config *olsr_cnf = &conf;
bool changes_neighborhood, changes_topology;
static struct link_entry link1 = {.linkcost = 1024};
struct interface_olsr *if_ifwithaddr(const union olsr_ip_addr *a) { return NULL; }
struct link_entry *get_best_link_to_neighbor(const union olsr_ip_addr *a) { return &link1; }
struct mid_address *mid_lookup_aliases(const union olsr_ip_addr *a) { return NULL; }
static union olsr_ip_addr main_addr;
union olsr_ip_addr *mid_lookup_main_addr(const union olsr_ip_addr *a) {
  return a->v4.s_addr == htonl(0x0a000004) ? &main_addr : NULL;
}
void signal_link_changes(bool b) {}
void olsr_exit(const char *msg, int code) { abort(); }
void *olsr_malloc(size_t n, const char *label) {
  void *ptr = calloc(1, n);
  if (!ptr)
    abort();
  return ptr;
}
struct olsr_cookie_info *def_timer_ci;
int main(void) {
  olsr_init_timers();
  def_timer_ci = olsr_alloc_cookie("default", OLSR_COOKIE_TYPE_TIMER);
  olsr_init_neighbor_table();
  olsr_init_two_hop_table();
  struct neighbor_entry nbr = {.status = SYM, .willingness = WILL_DEFAULT};
  nbr.neighbor_main_addr.v4.s_addr = htonl(0x0a000002);
  nbr.neighbor_2_list.next = nbr.neighbor_2_list.prev = &nbr.neighbor_2_list;
  struct neighbor_entry *head = &neighbortable[olsr_ip_hashing(&nbr.neighbor_main_addr)];
  head->next = head->prev = &nbr;
  nbr.next = nbr.prev = head;
  struct hello_neighbor other = {.status = SYM_NEIGH, .cost = 1024};
  other.address.v4.s_addr = htonl(0x0a000003);
  struct hello_message hello = {.vtime = 75000, .neighbors = &other};
  process_message_neighbors(&nbr, &hello);
  struct neighbor_2_list_entry *row = olsr_lookup_my_neighbors(&nbr, &other.address);
  if (!row || !row->nbr2_list_timer)
    return 1;
  olsr_calculate_lq_mpr();
  if (!nbr.is_mpr)
    return 2;
  nbr.willingness = WILL_NEVER;
  olsr_calculate_lq_mpr();
  if (nbr.is_mpr)
    return 3;
  nbr.willingness = WILL_DEFAULT;
  main_addr = other.address;
  struct hello_neighbor alt = other;
  alt.address.v4.s_addr = htonl(0x0a000004);
  other.next = &alt;
  other.cost = 2048;
  changes_neighborhood = changes_topology = false;
  process_message_neighbors(&nbr, &hello);
  if (changes_neighborhood || changes_topology)
    return 9;
  alt.cost = other.cost = LINK_COST_BROKEN;
  process_message_neighbors(&nbr, &hello);
  if (!changes_neighborhood || !changes_topology)
    return 10;
  other.cost = 1024;
  changes_neighborhood = changes_topology = false;
  process_message_neighbors(&nbr, &hello);
  if (!changes_neighborhood || !changes_topology)
    return 11;
  alt.status = NOT_NEIGH;
  alt.address.v4.s_addr = htonl(0x0a000004);
  process_message_neighbors(&nbr, &hello);
  if (!olsr_lookup_my_neighbors(&nbr, &other.address))
    return 4;
  other.next = NULL;
  other.status = NOT_NEIGH;
  process_message_neighbors(&nbr, &hello);
  if (olsr_lookup_my_neighbors(&nbr, &other.address))
    return 5;
  olsr_calculate_lq_mpr();
  if (nbr.is_mpr)
    return 6;
  other.status = SYM_NEIGH;
  process_message_neighbors(&nbr, &hello);
  row = olsr_lookup_my_neighbors(&nbr, &other.address);
  if (!row || !row->nbr2_list_timer)
    return 7;
  row->nbr2_list_timer->timer_cb(row->nbr2_list_timer->timer_cb_context);
  if (olsr_lookup_my_neighbors(&nbr, &other.address))
    return 8;
  puts("first HELLO, expiry, withdrawal, conflicting reports and WILL_NEVER OK");
  return 0;
}
