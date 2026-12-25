// cachesim: reads a memory trace on stdin and reports cache statistics.
#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cache.h"

static void usage(FILE *out) {
  fprintf(out,
          "usage: cachesim [options] < trace\n"
          "  --size BYTES      L1 size (default 32768)\n"
          "  --block BYTES     block size, shared by L1 and L2 (default 64)\n"
          "  --ways N          L1 associativity (default 8)\n"
          "  --policy lru|fifo replacement policy for both levels (default lru)\n"
          "  --l2size BYTES    add an L2 cache of this size\n"
          "  --l2ways N        L2 associativity (default 8)\n"
          "Sizes and ways must be powers of two.\n"
          "Trace lines: R or W, then a hexadecimal address.\n");
}

static int parseInt(const char *option, const char *text) {
  char *end;
  errno = 0;
  long value = strtol(text, &end, 10);
  if (errno || end == text || *end || value <= 0 || value > INT_MAX) {
    fprintf(stderr, "bad value '%s' for %s\n", text, option);
    exit(1);
  }
  return (int)value;
}

static Cache *createOrExit(const char *name, int size, int block, int ways, Policy policy,
                           Cache *next) {
  Cache *c = cacheCreate(size, block, ways, policy, next);
  if (!c) {
    fprintf(stderr,
            "cannot create %s: size, block and ways must be powers of two, "
            "and size at least block * ways\n", name);
    cacheFree(next);
    exit(1);
  }
  return c;
}

static void printStats(const char *name, const Cache *c) {
  uint64_t accesses = c->hits + c->misses;
  double rate = accesses ? 100.0 * (double)c->misses / (double)accesses : 0.0;
  printf("%s accesses:   %" PRIu64 "\n", name, accesses);
  printf("%s hits:       %" PRIu64 "\n", name, c->hits);
  printf("%s misses:     %" PRIu64 "\n", name, c->misses);
  printf("%s evictions:  %" PRIu64 "\n", name, c->evictions);
  printf("%s writebacks: %" PRIu64 "\n", name, c->writebacks);
  printf("%s miss rate:  %.2f%%\n", name, rate);
}

static int runTrace(Cache *l1) {
  char op;
  uint64_t address;
  int fields;
  while ((fields = scanf(" %c %" SCNx64, &op, &address)) == 2) {
    if (op != 'R' && op != 'W') {
      fprintf(stderr, "bad operation '%c'\n", op);
      return 1;
    }
    cacheAccess(l1, address, op == 'W');
  }
  if (fields != EOF) {
    fprintf(stderr, "bad line in trace\n");
    return 1;
  }
  return 0;
}

int main(int argc, char **argv) {
  int size = 32768, block = 64, ways = 8, l2size = 0, l2ways = 8;
  bool l2waysGiven = false;
  Policy policy = LRU;

  for (int i = 1; i < argc; i++) {
    const char *option = argv[i];
    if (!strcmp(option, "--help")) { usage(stdout); return 0; }
    if (i + 1 == argc) {
      fprintf(stderr, "unknown option or missing value: %s\n", option);
      usage(stderr);
      return 1;
    }
    const char *value = argv[++i];
    if (!strcmp(option, "--size")) size = parseInt(option, value);
    else if (!strcmp(option, "--block")) block = parseInt(option, value);
    else if (!strcmp(option, "--ways")) ways = parseInt(option, value);
    else if (!strcmp(option, "--l2size")) l2size = parseInt(option, value);
    else if (!strcmp(option, "--l2ways")) { l2ways = parseInt(option, value); l2waysGiven = true; }
    else if (!strcmp(option, "--policy") && !strcmp(value, "lru")) policy = LRU;
    else if (!strcmp(option, "--policy") && !strcmp(value, "fifo")) policy = FIFO;
    else {
      fprintf(stderr, "bad option: %s %s\n", option, value);
      usage(stderr);
      return 1;
    }
  }
  if (l2waysGiven && !l2size) {
    fprintf(stderr, "--l2ways needs --l2size\n");
    return 1;
  }

  Cache *l2 = l2size ? createOrExit("L2", l2size, block, l2ways, policy, NULL) : NULL;
  Cache *l1 = createOrExit("L1", size, block, ways, policy, l2);

  int status = runTrace(l1);
  if (status == 0) {
    printStats("L1", l1);
    if (l2) printStats("L2", l2);
  }
  cacheFree(l1);
  cacheFree(l2);
  return status;
}
