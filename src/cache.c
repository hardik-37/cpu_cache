#include "cache.h"

#include <stdlib.h>

static bool isPowerOfTwo(int x) { return x > 0 && (x & (x - 1)) == 0; }

Cache *cacheCreate(int size, int blockSize, int ways, Policy policy, Cache *next) {
  if (!isPowerOfTwo(size) || !isPowerOfTwo(blockSize) || !isPowerOfTwo(ways)) return NULL;
  int64_t setBytes = (int64_t)blockSize * ways;  // 64-bit so it cannot overflow
  if (size < setBytes) return NULL;

  Cache *c = calloc(1, sizeof *c);
  if (!c) return NULL;
  c->blockSize = blockSize;
  c->ways = ways;
  c->sets = (int)(size / setBytes);
  c->policy = policy;
  c->next = next;
  c->lines = calloc((size_t)c->sets * ways, sizeof *c->lines);  // all invalid
  if (!c->lines) {
    free(c);
    return NULL;
  }
  return c;
}

void cacheAccess(Cache *c, uint64_t address, bool isWrite) {
  uint64_t block = address / c->blockSize;  // drop the offset
  uint64_t index = block % c->sets;
  uint64_t tag = block / c->sets;
  Line *set = &c->lines[index * c->ways];
  c->clock++;

  for (int i = 0; i < c->ways; i++) {
    if (set[i].valid && set[i].tag == tag) {
      c->hits++;
      if (c->policy == LRU) set[i].stamp = c->clock;  // the only LRU/FIFO difference
      if (isWrite) set[i].dirty = true;
      return;
    }
  }

  c->misses++;
  Line *victim = &set[0];
  for (int i = 0; i < c->ways; i++) {
    if (!set[i].valid) { victim = &set[i]; break; }  // an empty line is best
    if (set[i].stamp < victim->stamp) victim = &set[i];
  }

  if (victim->valid) {
    c->evictions++;
    if (victim->dirty) {
      c->writebacks++;
      // Rebuild the old block's address from its tag and index.
      uint64_t old = (victim->tag * c->sets + index) * c->blockSize;
      if (c->next) cacheAccess(c->next, old, true);
    }
  }
  if (c->next) cacheAccess(c->next, address, false);  // fetch the block
  *victim = (Line){.valid = true, .dirty = isWrite, .tag = tag, .stamp = c->clock};
}

void cacheFree(Cache *c) {
  if (!c) return;
  free(c->lines);
  free(c);
}
