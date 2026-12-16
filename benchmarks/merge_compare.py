import csv
from collections import defaultdict
from pathlib import Path
from statistics import median

import matplotlib.pyplot as plt

folder = Path("benchmarks/results/merge_comparison")

with open(folder / "samples.csv") as file:
    rows = list(csv.DictReader(file))

assert len(rows) == 168

groups = defaultdict(list)

for row in rows:
    key = (
        int(row["subarrays"]),
        int(row["workers"]),
        row["algorithm"]
    )

    groups[key].append(row)

results = {}

for key, samples in groups.items():
    assert len(samples) == 7

    results[key] = {
        phase: median(float(row[phase]) for row in samples)
        for phase in ["worker_ms", "merge_ms", "total_ms"]
    }

# Save summary.
with open(folder / "summary.csv", "w", newline="") as file:
    writer = csv.writer(file)

    writer.writerow([
        "subarrays", "workers", "algorithm",
        "worker_ms", "merge_ms", "total_ms"
    ])

    for key, result in sorted(results.items()):
        writer.writerow([*key, *result.values()])

# Compare speedups.
for n in [16, 64, 256, 512]:
    for t in [1, 8, 16]:
        scan = results[n, t, "scan"]
        heap = results[n, t, "heap"]

        merge_speedup = scan["merge_ms"] / heap["merge_ms"]
        total_speedup = scan["total_ms"] / heap["total_ms"]

        print(
            f"{n:3} partitions | {t:2} workers | "
            f"Merge: {merge_speedup:.2f}x | "
            f"Total: {total_speedup:.2f}x"
        )

# Plot latency comparison at 16 workers.
partitions = [16, 64, 256, 512]

fig, axes = plt.subplots(1, 2, figsize=(10, 4))

for ax, phase, title in zip(
    axes,
    ["merge_ms", "total_ms"],
    ["Serial merge", "End-to-end runtime"]
):
    for algorithm in ["scan", "heap"]:
        values = [
            results[n, 16, algorithm][phase]
            for n in partitions
        ]

        ax.plot(partitions, values, marker="o",
                label=algorithm)

    ax.set_xscale("log", base=2)
    ax.set_yscale("log")
    ax.set_xticks(partitions, labels=partitions)
    ax.set_xlabel("Number of subarrays")
    ax.set_ylabel("Median latency (ms)")
    ax.set_title(title)
    ax.grid(alpha=0.3)
    ax.legend()

fig.suptitle("Merge strategy comparison")
fig.tight_layout()
fig.savefig(folder / "merge_comparison.png", dpi=200)