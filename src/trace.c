// trace: prints the memory accesses made by C = A * B, without doing the maths.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { A, B, C };  // the matrices sit one after another in memory

static int n;

static int min(int a, int b) { return a < b ? a : b; }

static void touch(char op, int matrix, int row, int col) {
  long address = 0x100000 + 8L * ((long)matrix * n * n + (long)row * n + col);
  printf("%c %lx\n", op, (unsigned long)address);
}

// Walks down a column of B: every step jumps a whole row ahead.
static void naive(void) {
  for (int i = 0; i < n; i++)
    for (int j = 0; j < n; j++) {
      for (int k = 0; k < n; k++) { touch('R', A, i, k); touch('R', B, k, j); }
      touch('W', C, i, j);
    }
}

// Walks along rows of B and C: uses a whole block before moving on.
static void reordered(void) {
  for (int i = 0; i < n; i++)
    for (int k = 0; k < n; k++) {
      touch('R', A, i, k);
      for (int j = 0; j < n; j++) { touch('R', B, k, j); touch('R', C, i, j); touch('W', C, i, j); }
    }
}

// The reordered loops on bs x bs tiles that fit in the cache.
static void blocked(int bs) {
  for (int ii = 0; ii < n; ii += bs)
    for (int kk = 0; kk < n; kk += bs)
      for (int jj = 0; jj < n; jj += bs)
        for (int i = ii; i < min(ii + bs, n); i++)
          for (int k = kk; k < min(kk + bs, n); k++) {
            touch('R', A, i, k);
            for (int j = jj; j < min(jj + bs, n); j++) {
              touch('R', B, k, j); touch('R', C, i, j); touch('W', C, i, j);
            }
          }
}

int main(int argc, char **argv) {
  n = argc > 2 ? atoi(argv[2]) : 0;
  int bs = argc > 3 ? atoi(argv[3]) : 16;
  if (argc < 3 || argc > 4 || n < 1 || n > 4096 || bs < 1 || bs > 4096) {
    fprintf(stderr, "usage: trace naive|reordered|blocked N [TILE]   (1 to 4096, TILE default 16)\n");
    return 1;
  }
  if (!strcmp(argv[1], "naive")) naive();
  else if (!strcmp(argv[1], "reordered")) reordered();
  else if (!strcmp(argv[1], "blocked")) blocked(bs);
  else { fprintf(stderr, "unknown version '%s'\n", argv[1]); return 1; }
  return 0;
}
