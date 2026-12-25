#!/usr/bin/env python3
"""Run the simulator over many settings and draw the README charts into docs/.

Also writes the numbers behind each chart to docs/*.csv. Needs matplotlib.
"""
import csv
import subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.ticker import PercentFormatter

ROOT = Path(__file__).resolve().parent.parent
DOCS = ROOT / "docs"
INK, MUTED, GRID = "#191919", "#666666", "#e6e6e6"
BLUE, ORANGE = "#257de0", "#f47230"
BLUE_RAMP = ["#84b9f3", "#338ced", "#1b64be", "#0e3d7e"]  # ordered: few to many ways


def simulate(n, size, ways, version="naive"):
    """Return (L1 misses, L1 miss rate in percent)."""
    trace = subprocess.Popen([ROOT / "build/trace", version, str(n)], stdout=subprocess.PIPE)
    out = subprocess.run([ROOT / "build/cachesim", "--size", str(size), "--ways", str(ways)],
                         stdin=trace.stdout, capture_output=True, text=True, check=True).stdout
    trace.stdout.close()
    if trace.wait() != 0:
        raise RuntimeError("trace failed")
    stats = dict(line.split(":") for line in out.splitlines())
    return int(stats["L1 misses"]), float(stats["L1 miss rate"].strip().rstrip("%"))


def sweep(jobs):
    with ThreadPoolExecutor() as pool:
        return list(pool.map(lambda job: simulate(*job), jobs))


def write_csv(name, header, rows):
    with open(DOCS / name, "w", newline="") as f:
        writer = csv.writer(f, lineterminator="\n")
        writer.writerow(header)
        writer.writerows(rows)


def new_chart(title, xlabel):
    plt.rcParams.update({"font.size": 11, "text.color": INK, "axes.labelcolor": MUTED,
                         "xtick.color": MUTED, "ytick.color": MUTED})
    fig, ax = plt.subplots(figsize=(8, 4.5), layout="constrained")
    ax.set_title(title, loc="left", fontweight="bold", pad=12)
    ax.set_xlabel(xlabel)
    ax.set_ylabel("L1 miss rate")
    ax.yaxis.set_major_formatter(PercentFormatter(decimals=0))
    ax.grid(axis="y", color=GRID, linewidth=0.8)
    ax.set_axisbelow(True)
    ax.tick_params(length=0)
    for side in ("top", "right", "left"):
        ax.spines[side].set_visible(False)
    ax.spines["bottom"].set_color(GRID)
    return fig, ax


def plot_matrix_size():
    sizes = list(range(120, 137))
    normal = sweep([(n, 32768, 8) for n in sizes])
    full = sweep([(n, 32768, 512) for n in sizes])
    write_csv("matrix_size.csv", ["n", "misses_8way", "rate_8way", "misses_full", "rate_full"],
              [(n, *a, *b) for n, a, b in zip(sizes, normal, full)])

    fig, ax = new_chart("Naive multiply: conflict misses spike at N = 128", "Matrix size N")
    ax.plot(sizes, [r for _, r in normal], color=BLUE, linewidth=2, marker="o", markersize=6,
            label="8-way, 64 sets")
    ax.plot(sizes, [r for _, r in full], color=ORANGE, linewidth=2, marker="s", markersize=6,
            label="Fully associative, 512 ways")
    peak = normal[sizes.index(128)][1]
    ax.annotate(f"{peak:.1f}%", (128, peak), xytext=(9, -3), textcoords="offset points", color=INK)
    ax.set_xticks(sizes[::2])
    ax.set_ylim(0, 60)
    ax.legend(frameon=False, loc="upper left")
    fig.savefig(DOCS / "matrix_size.png", dpi=160)


def plot_cache_size():
    sizes = [2**k * 1024 for k in range(2, 9)]
    all_ways = [1, 2, 4, 8]
    jobs = [(127, size, ways) for ways in all_ways for size in sizes]
    results = dict(zip(jobs, sweep(jobs)))
    write_csv("cache_size.csv", ["size_bytes", "ways", "misses", "miss_rate"],
              [(size, ways, *results[n, size, ways]) for n, size, ways in jobs])

    fig, ax = new_chart("Naive multiply, N = 127: miss rate by cache size and ways",
                        "L1 size (64-byte blocks, LRU)")
    for ways, color, marker in zip(all_ways, BLUE_RAMP, "osD^"):
        ax.plot(range(len(sizes)), [results[127, size, ways][1] for size in sizes], color=color,
                linewidth=2, marker=marker, markersize=6,
                label=f"{ways}-way" if ways > 1 else "1-way (direct-mapped)")
    ax.set_xticks(range(len(sizes)), [f"{size // 1024} KB" for size in sizes])
    ax.set_ylim(0, 65)
    ax.legend(frameon=False, loc="upper right")
    fig.savefig(DOCS / "cache_size.png", dpi=160)


def main():
    DOCS.mkdir(exist_ok=True)
    plot_matrix_size()
    plot_cache_size()
    print(f"charts and CSV files written to {DOCS}")


if __name__ == "__main__":
    main()
