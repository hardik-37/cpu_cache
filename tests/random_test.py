#!/usr/bin/env python3
"""Compare cachesim with an independent Python model on random traces.

usage: random_test.py [TRACES] [SEED]
"""
import random
import subprocess
import sys
from collections import OrderedDict
from pathlib import Path

SIM = Path(__file__).resolve().parent.parent / "build" / "cachesim"


class Model:
    """Each set is an OrderedDict of block number -> dirty, next victim first."""

    def __init__(self, size, block, ways, policy, next_level=None):
        self.block, self.ways, self.policy, self.next = block, ways, policy, next_level
        self.sets = [OrderedDict() for _ in range(size // block // ways)]
        self.hits = self.misses = self.evictions = self.writebacks = 0

    def access(self, address, write):
        block = address // self.block
        lines = self.sets[block % len(self.sets)]
        if block in lines:
            self.hits += 1
            lines[block] |= write
            if self.policy == "lru":
                lines.move_to_end(block)
            return
        self.misses += 1
        if len(lines) == self.ways:
            old, dirty = lines.popitem(last=False)
            self.evictions += 1
            if dirty:
                self.writebacks += 1
                if self.next:
                    self.next.access(old * self.block, True)
        if self.next:
            self.next.access(address, False)
        lines[block] = write

    def counts(self):
        return [self.hits + self.misses, self.hits, self.misses, self.evictions, self.writebacks]


def one_trace(rng):
    block = 2 ** rng.randint(2, 7)
    ways, l2ways = 2 ** rng.randint(0, 4), 2 ** rng.randint(0, 4)
    size = block * ways * 2 ** rng.randint(0, 4)
    l2size = block * l2ways * 2 ** rng.randint(0, 6) if rng.random() < 0.5 else 0
    policy = rng.choice(["lru", "fifo"])

    base = rng.choice([0, 0x100000, 2**64 - 8 * size])  # include very high addresses
    span = rng.choice([1, 2, 4, 8]) * size
    trace = [(rng.random() < 0.3, base + rng.randrange(span)) for _ in range(rng.randint(0, 3000))]

    l2 = Model(l2size, block, l2ways, policy) if l2size else None
    l1 = Model(size, block, ways, policy, l2)
    for write, address in trace:
        l1.access(address, write)

    args = ["--size", size, "--block", block, "--ways", ways, "--policy", policy]
    if l2:
        args += ["--l2size", l2size, "--l2ways", l2ways]
    args = [str(a) for a in args]
    text = "".join(f"{'W' if w else 'R'} {a:x}\n" for w, a in trace)
    out = subprocess.run([SIM, *args], input=text, capture_output=True, text=True, check=True).stdout
    actual = [int(line.split()[-1]) for line in out.splitlines() if "rate" not in line]
    expected = l1.counts() + (l2.counts() if l2 else [])
    return args, expected, actual


def main():
    traces = int(sys.argv[1]) if len(sys.argv) > 1 else 500
    seed = int(sys.argv[2]) if len(sys.argv) > 2 else 1
    rng = random.Random(seed)
    for i in range(traces):
        args, expected, actual = one_trace(rng)
        if expected != actual:
            sys.exit(f"FAIL  trace {i}, seed {seed}: {' '.join(args)}\n"
                     f"  model    {expected}\n  cachesim {actual}")
    print(f"ok    {traces} random traces match the Python model (seed {seed})")


if __name__ == "__main__":
    main()
