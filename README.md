# CPU cache simulator

Simulates a one- or two-level CPU cache in C, and uses it to explain why one version of matrix multiplication is 13 times faster than another.

## Build and run

Needs gcc, make and Python 3 on Linux or WSL. The charts also need matplotlib.

```bash
make          # builds build/cachesim, build/trace and build/bench
make test     # hand-worked traces, reference results, 500 random traces
make plots    # redraws the charts in docs/
```

Simulate a matrix multiplication:

```bash
./build/trace naive 128 | ./build/cachesim --size 32768 --block 64 --ways 8
```

Add an L2 cache:

```bash
./build/trace naive 128 | ./build/cachesim --l2size 262144 --l2ways 8
```

Time the real thing (N = 1024, tile size 64, median of 7 runs):

```bash
./build/bench all 1024 64 7
```

A trace has one access per line: `R` or `W`, then a hexadecimal address. `./build/cachesim --help` lists every option.

## Design

- Set-associative, with LRU or FIFO replacement. The two differ by one line: LRU updates a line's stamp on every hit, FIFO only when the block is loaded.
- Write-back and write-allocate.
- L2 receives L1's misses as reads and L1's dirty evictions as writes. It is neither inclusive nor exclusive.

| File | Contents |
|---|---|
| `src/cache.c` | The simulator |
| `src/main.c` | Options, trace input, results |
| `src/trace.c` | Addresses touched by each matrix version |
| `src/bench.c` | Real timings |
| `tests/run.sh` | Hand-worked traces and reference results |
| `tests/random_test.py` | Independent Python model, compared on random traces |
| `web/index.html` | Interactive visualizer: open it in a browser |
| `scripts/plot.py` | Parameter sweeps and charts |

## Visualizer

Open `web/index.html` in a browser. Choose a cache size, block size, ways and policy, then step through a trace and watch blocks hit, miss and get evicted while the C code that ran is highlighted. It simulates one level, using a JavaScript port of `cacheAccess`.

## Three ways to multiply matrices

Simulated: N = 128, 32 KB 8-way L1, 64-byte blocks, LRU, tile size 16. Real time: N = 1024, tile size 64, `gcc -O2`, median of 7 runs on a virtualised Intel Xeon with a 48 KB L1.

| Version | Accesses | L1 misses | L1 miss rate | Real time |
|---|---|---|---|---|
| Naive (i, j, k) | 4,210,688 | 2,133,024 | 50.66% | 5.485 s |
| Reordered (i, k, j) | 6,307,840 | 266,240 | 4.22% | 0.411 s |
| Blocked | 6,422,528 | 37,336 | 0.58% | 0.458 s |

C stores rows together. The naive version walks down columns of B and uses one value from each block before moving on. The reordered version walks along rows and uses all eight.

**Blocking did not help real run time here.** It cut simulated L1 misses by 7 times compared with reordering, but ran about 11% slower. Row-by-row access is the easy case for a hardware prefetcher, which the simulator does not model, and blocking adds loop overhead. These are the likely reasons; I have not isolated them with hardware counters.

As a cross-check, Cachegrind with the same L1 settings, running the real program at N = 256, reports data misses within 3% of the simulator. Its count also covers program setup and result checking.

| Version, N = 256 | Simulator | Cachegrind |
|---|---|---|
| Naive | 16,923,648 | 16,982,994 |
| Reordered | 2,113,536 | 2,172,888 |

## Why N = 128 is special

![Miss rate against matrix size](docs/matrix_size.png)

| N | 8-way misses | 8-way miss rate | Fully associative miss rate |
|---|---|---|---|
| 127 | 260,302 | 6.33% | 6.33% |
| **128** | **2,133,024** | **50.66%** | **6.32%** |
| 129 | 272,722 | 6.33% | 6.33% |

At N = 128 a row is 1024 bytes, exactly 16 blocks. Walking down a column therefore lands on only 64 / 16 = 4 sets. Those hold 4 * 8 = 32 lines, but a column needs 128, so blocks push each other out while the rest of the cache goes unused.

These are conflict misses. A fully associative cache of the same size (`--ways 512`) removes the spike, which confirms the cause.

## Cache size and associativity

![Miss rate against cache size and ways](docs/cache_size.png)

At N = 127, going from one way to two removes most of the conflicts between 16 KB and 64 KB, and more ways add little. In very small caches, more ways can be worse: LRU evicts each block just before the loop returns to it.

The numbers behind both charts are in `docs/*.csv`.

## What the simulator leaves out

- Hardware prefetching
- Latency: it counts misses, not time
- Vector instructions and out-of-order execution
- Virtual memory: it uses trace addresses directly
- Other cores and coherence
