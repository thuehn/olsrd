#!/usr/bin/env bash
# Run from any directory. Optionally point at a prepared OpenWrt source tree.
set -euo pipefail
tests=$(cd "$(dirname "$0")" && pwd)
cd "${1:-$tests/../..}"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
flags=(-std=gnu11 -O2 -Isrc -Ilib -Ilib/info -Ilib/arprefresh/src -Ilib/nameservice/src
       -Ilib/pud/nmealib/include -Ilib/pud/wireformat/include -DNODEBUG -DNDEBUG)
case $(uname -s) in
  Darwin) flags+=(-Wl,-dead_strip -Wno-implicit-const-int-float-conversion) ;;
  Linux) flags+=(-ffunction-sections -fdata-sections -Wl,--gc-sections) ;;
  *) echo "Use Linux or macOS" >&2; exit 1 ;;
esac
run_test() {
  local name=$1
  shift
  echo "Testing $name"
  "${CC:-cc}" "${flags[@]}" "$tests/$name.c" "$@" -o "$out/$name"
  (cd "$out" && "./$name")
}
common=(src/common/list.c src/common/olsrd_avl.c)
run_test check "${common[@]}" src/scheduler.c
run_test tc "${common[@]}" src/lq_plugin.c
run_test backoff "${common[@]}" src/lq_plugin.c
run_test mpr "${common[@]}" src/{scheduler,neighbor_table,two_hop_neighbor_table,hashing,lq_mpr,olsr_cookie}.c
run_test hosts src/common/list.c
run_test info lib/info/http_headers.c src/common/autobuf.c
if [[ $(uname -s) == Linux ]]; then
  run_test arp
  run_test routes
fi
