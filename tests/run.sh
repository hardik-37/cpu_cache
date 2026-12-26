#!/usr/bin/env bash
# Small traces worked out by hand, plus the reference matrix results.
cd "$(dirname "$0")/.." || exit 1
sim=build/cachesim
fail=0

report() {  # name, expected, actual
  if [ "$2" = "$3" ]; then echo "ok    $1"
  else echo "FAIL  $1: expected '$2', got '$3'"; fail=1; fi
}

# Prints "hits misses evictions writebacks" for one level.
counts() { awk -v l="$1" '$1==l && $2!="accesses:" && $2!="miss" {printf "%s%s", s, $3; s=" "}'; }

check() {  # name, trace ("R 0, R 8"), expected counts, options...
  local name=$1 trace=$2 expected=$3; shift 3
  report "$name" "$expected" "$(tr ',' '\n' <<<"$trace" | $sim --size 128 --block 64 "$@" | counts L1)"
}

#      name                      trace                       H M E W
check "same block hits"         "R 0,R 8,R 3f,R 40"         "2 2 0 0" --ways 1
check "two blocks clash"        "R 0,R 80,R 0"              "0 3 2 0" --ways 1
check "two ways fix it"         "R 0,R 80,R 0"              "1 2 0 0" --ways 2
check "LRU keeps recent"        "R 0,R 40,R 0,R 80,R 0"     "2 3 1 0" --ways 2
check "FIFO drops oldest"       "R 0,R 40,R 0,R 80,R 0"     "1 4 2 0" --ways 2 --policy fifo
check "dirty line written back" "W 0,R 80"                  "0 2 1 1" --ways 1
check "write hit makes dirty"   "R 0,W 0,R 80"              "1 2 1 1" --ways 1
check "empty trace"             ""                          "0 0 0 0" --ways 1

l2() { tr ',' '\n' <<<"$1" | $sim --size 128 --ways 1 --l2size 1024 | counts L2; }
report "L2 keeps what L1 drops"   "1 3 0 0" "$(l2 'R 0,R 40,R 80,R 0')"
report "L1 writeback reaches L2"  "1 2 0 0" "$(l2 'W 0,R 80')"

rejects() {  # name, input, options...
  local name=$1 input=$2; shift 2
  local result=accepted
  # Exactly 1: a sanitizer failure also exits with 1, so look at stderr too.
  local err; err=$(printf '%s' "$input" | $sim "$@" 2>&1 >/dev/null); local code=$?
  if [ $code -eq 1 ] && ! grep -q -e Sanitizer -e 'runtime error' <<<"$err"; then result=rejected; fi
  report "$name" rejected "$result"
}
rejects "size not a power of two"  ""       --size 100
rejects "cache smaller than a set" ""       --size 64 --ways 2
rejects "value is not a number"    ""       --ways 8x
rejects "bad operation"            "X 10"
rejects "bad address"              "R zz"
rejects "truncated line"           "R 0
W"

matrix() {  # version, N, expected "accesses misses", options...
  local version=$1 size=$2 expected=$3; shift 3
  report "$version $size $*" "$expected" \
    "$(build/trace "$version" "$size" 16 | $sim "$@" | awk '/accesses|misses/ {printf "%s%s", s, $3; s=" "}')"
}
matrix naive     128 "4210688 2133024"
matrix reordered 128 "6307840 266240"
matrix blocked   128 "6422528 37336"
matrix naive     127 "4112895 260302"
matrix naive     129 "4310019 272722"

report "bench versions agree" "all results match" "$(build/bench all 100 16 | tail -1)"
exit $fail
