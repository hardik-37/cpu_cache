// bench: times the real matrix multiplications.
#define _POSIX_C_SOURCE 200809L
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { MAX_RUNS = 101 };

static int n, bs;
static double *a, *b, *c;

static int min(int x, int y) { return x < y ? x : y; }

static void naive(void) {
  for (int i = 0; i < n; i++)
    for (int j = 0; j < n; j++) {
      double sum = 0;
      for (int k = 0; k < n; k++) sum += a[(size_t)i * n + k] * b[(size_t)k * n + j];
      c[(size_t)i * n + j] = sum;
    }
}

static void reordered(void) {
  for (int i = 0; i < n; i++)
    for (int k = 0; k < n; k++) {
      double x = a[(size_t)i * n + k];
      const double *bRow = &b[(size_t)k * n];
      double *cRow = &c[(size_t)i * n];
      for (int j = 0; j < n; j++) cRow[j] += x * bRow[j];
    }
}

static void blocked(void) {
  for (int ii = 0; ii < n; ii += bs)
    for (int kk = 0; kk < n; kk += bs)
      for (int jj = 0; jj < n; jj += bs) {
        int iEnd = min(ii + bs, n), kEnd = min(kk + bs, n), jEnd = min(jj + bs, n);
        for (int i = ii; i < iEnd; i++)
          for (int k = kk; k < kEnd; k++) {
            double x = a[(size_t)i * n + k];
            const double *bRow = &b[(size_t)k * n];
            double *cRow = &c[(size_t)i * n];
            for (int j = jj; j < jEnd; j++) cRow[j] += x * bRow[j];
          }
      }
}

static double now(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}

static int compareDoubles(const void *x, const void *y) {
  double p = *(const double *)x, q = *(const double *)y;
  return (p > q) - (p < q);
}

int main(int argc, char **argv) {
  static const struct { const char *name; void (*run)(void); } versions[] = {
      {"naive", naive}, {"reordered", reordered}, {"blocked", blocked}};
  const char *which = argc > 1 ? argv[1] : "";
  n = argc > 2 ? atoi(argv[2]) : 0;
  bs = argc > 3 ? atoi(argv[3]) : 64;
  int runs = argc > 4 ? atoi(argv[4]) : 1;
  bool all = !strcmp(which, "all"), known = all;
  for (int v = 0; v < 3; v++) known = known || !strcmp(which, versions[v].name);
  if (!known || argc > 5 || n < 1 || n > 8192 || bs < 1 || bs > 8192 || runs < 1 || runs > MAX_RUNS) {
    fprintf(stderr, "usage: bench all|naive|reordered|blocked N [TILE] [RUNS]\n"
                    "  N and TILE 1 to 8192 (TILE default 64), RUNS 1 to %d (default 1)\n", MAX_RUNS);
    return 1;
  }

  // One allocation, so A, B and C are adjacent as they are in trace.c.
  size_t cells = (size_t)n * n, bytes = cells * sizeof(double);
  void *memory = NULL;
  double *expected = malloc(bytes);
  if (posix_memalign(&memory, 4096, 3 * bytes) || !expected) {
    fprintf(stderr, "out of memory\n");
    return 1;
  }
  a = memory;
  b = a + cells;
  c = b + cells;
  // Small whole numbers make every sum exact, so results can be compared with ==.
  for (size_t i = 0; i < cells; i++) {
    a[i] = (double)(i * 7 % 10);
    b[i] = (double)(i * 3 % 11);
  }

  bool haveExpected = false;
  double times[3][MAX_RUNS];
  // Interleave the versions so slow drift on the machine affects all of them.
  for (int r = 0; r < runs; r++)
    for (int v = 0; v < 3; v++) {
      if (!all && strcmp(which, versions[v].name)) continue;
      memset(c, 0, bytes);  // also touches the pages before timing starts
      double start = now();
      versions[v].run();
      times[v][r] = now() - start;
      if (!haveExpected) {
        memcpy(expected, c, bytes);
        haveExpected = true;
      }
      for (size_t i = 0; i < cells; i++)
        if (c[i] != expected[i]) {
          fprintf(stderr, "%s gave a different result\n", versions[v].name);
          return 1;
        }
    }

  for (int v = 0; v < 3; v++) {
    if (!all && strcmp(which, versions[v].name)) continue;
    qsort(times[v], (size_t)runs, sizeof(double), compareDoubles);
    double median = (times[v][(runs - 1) / 2] + times[v][runs / 2]) / 2;
    printf("%-10s median %.3f s  (min %.3f, max %.3f, %d run%s)\n", versions[v].name, median,
           times[v][0], times[v][runs - 1], runs, runs == 1 ? "" : "s");
  }
  if (all) printf("all results match\n");
  free(expected);
  free(memory);
  return 0;
}
