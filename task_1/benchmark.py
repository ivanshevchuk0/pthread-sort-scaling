import csv
import re  # extract execution time from the output
import statistics  # median
import subprocess  # execute C
from pathlib import Path

import matplotlib.pyplot as plt

BUILD_DIR = Path(__file__).resolve().parents[1] / "build"
OUTPUT_DIR = BUILD_DIR / "benchmark"

configurations = [(100, 1000), (100, 2000), (20, 4000)]

thread_counts = [1, 2, 4, 8]

repetitions = 5


def run_test(n, k, t):
    output = subprocess.check_output(
        [BUILD_DIR / "tsort", str(n), str(k), str(t)],
        text=True,  # text=True returns the captured output as a Python string instead of bytes
    )

    match = re.search(r"Time: ([0-9.]+) s", output)  # regex

    if match is None:
        raise RuntimeError("Execution time not found")

    return float(
        match.group(1)
    )  # group(0) an entire match, while group(1) is first capturing group


results = {}

for n, k in configurations:
    results[(n, k)] = {}

    for t in thread_counts:
        times = []

        for _ in range(repetitions):
            elapsed = run_test(n, k, t)
            times.append(elapsed)

        median_time = statistics.median(times)
        # e.g {
        #     (100, 500): {1: 0.100, 2: 0.055, 4: 0.032, 8: 0.024},
        #     (200, 1000): {1: 0.800, 2: 0.420, 4: 0.230, 8: 0.150},
        # }
        results[(n, k)][t] = median_time

        print(f"n={n}, k={k}, t={t}: " f"{median_time:.6f} s")


OUTPUT_DIR.mkdir(parents=True, exist_ok=True)
plt.switch_backend("Agg")

plt.figure(figsize=(10, 6)) # canvas

for (n, k), measurements in results.items():
    times = [measurements[t] for t in thread_counts] # times.append(measurements[t])

    plt.plot(
        thread_counts,
        times,
        marker="o",
        label=f"n={n}, k={k}"
    )

plt.xlabel("Number of worker threads")
plt.ylabel("Median execution time (seconds)")
plt.title("Execution time vs. number of threads")
plt.xticks(thread_counts)
plt.legend()
plt.grid(True)
plt.tight_layout()
plt.savefig(OUTPUT_DIR / "execution_time.png", dpi=300)
plt.close()


plt.figure(figsize=(10, 6))

for (n, k), measurements in results.items():

    baseline = measurements[1]

    speedups = [
        baseline / measurements[t]
        for t in thread_counts
    ]

    plt.plot(
        thread_counts,
        speedups,
        marker="o",
        label=f"n={n}, k={k}"
    )

# Ideal speedup: S(t) = t
plt.plot(
    thread_counts,
    thread_counts,
    linestyle="--",
    label="Ideal speedup"
)

plt.xlabel("Number of worker threads")
plt.ylabel("Speedup")
plt.title("Actual speedup vs. ideal speedup")
plt.xticks(thread_counts)
plt.legend()
plt.grid(True)
plt.tight_layout()
plt.savefig(OUTPUT_DIR / "speedup.png", dpi=300)
plt.close()

with (OUTPUT_DIR / "benchmark_results.csv").open("w", newline="") as file:
    writer = csv.writer(file)

    writer.writerow([
        "n", "k", "t", "median_time", "speedup"
    ])
    for (n, k), measurements in results.items():
        for t, elapsed in measurements.items():
            writer.writerow([
                n,
                k,
                t,
                elapsed,
                measurements[1] / elapsed
            ])
