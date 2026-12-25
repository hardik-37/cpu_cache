#ifndef CACHE_H
#define CACHE_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { LRU, FIFO } Policy;

typedef struct {
  bool valid, dirty;
  uint64_t tag;
  uint64_t stamp;  // LRU: last use. FIFO: when it was loaded.
} Line;

typedef struct Cache {
  int blockSize, sets, ways;
  Policy policy;
  Line *lines;         // sets * ways entries; set s starts at lines[s * ways]
  struct Cache *next;  // next level (L2), or NULL for main memory
  uint64_t clock;
  uint64_t hits, misses, evictions, writebacks;
} Cache;

// Returns NULL if a parameter is not a power of two, if the cache is too small
// to hold one set, or if memory runs out. Does not take ownership of next.
Cache *cacheCreate(int size, int blockSize, int ways, Policy policy, Cache *next);

// Simulates one access. Write-back, write-allocate.
void cacheAccess(Cache *c, uint64_t address, bool isWrite);

// Frees this level only. NULL is allowed.
void cacheFree(Cache *c);

#endif
