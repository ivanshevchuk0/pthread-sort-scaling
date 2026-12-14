import argparse
import csv
import itertools
import os
import platform
import random
import re
import shlex
import statistics
import subprocess
from collections import defaultdict
from datetime import datetime, timezone
from pathlib import Path

import matplotlib
import matplotlib.pyplot as plt
from matplotlib.ticker import FuncFormatter, LogLocator, PercentFormatter


SIZE_SWEEP = [(32, k) for k in (128, 512, 1024, 2048, 4096)]
FIXED_TOTAL = [(65536 // k, k) for k in (256, 512, 1024, 2048, 4096)]
WORKLOADS = sorted(set(SIZE_SWEEP + FIXED_TOTAL))
WORKERS = (1, 2, 4, 8, 12, 16, 20, 24)
ROUNDS = 9
ORDER_SEED = 1729
TIME_LINE = re.compile(r"^Time: ([0-9]+\.[0-9]+) s$", re.MULTILINE)
RAW_FIELDS = ("round", "order", "n", "k", "elements", "workers", "seconds")
SUMMARY_FIELDS = (
    "n", "k", "elements", "workers", "samples", "median_s", "q1_s", "q3_s",
    "speedup", "efficiency",
)
COLORS = ("#006A82", "#A33E11", "#674495", "#447441", "#243550")
MARKERS = ("o", "s", "^", "D", "P")


def measure(binary, n, k, workers):
    command = [binary, str(n), str(k), str(workers)]
    run = subprocess.run(command, capture_output=True, text=True, timeout=60)
    if run.returncode != 0:
        raise RuntimeError(f"tsort {n} {k} {workers} failed: {run.stderr.strip()}")
    time_line = TIME_LINE.search(run.stdout)
    if time_line is None or float(time_line[1]) <= 0:
        raise RuntimeError(f"Missing positive elapsed time for {n=}, {k=}, {workers=}")
    return time_line[1]


def collect(binary):
    cases = [(n, k, p) for (n, k), p in itertools.product(WORKLOADS, WORKERS)]
    rng = random.Random(ORDER_SEED)
    samples = []
    for round_number in range(ROUNDS + 1):
        order = cases.copy()
        rng.shuffle(order)
        for position, (n, k, p) in enumerate(order, start=1):
            elapsed = measure(binary, n, k, p)
            if round_number > 0:
                samples.append((round_number, position, n, k, n * k, p, elapsed))
        label = f"Round {round_number}/{ROUNDS}" if round_number else "Warm-up"
        print(f"{label} finished ({len(cases)} cases)", flush=True)
    return samples


def summarize(samples):
    grouped = defaultdict(list)
    for _, _, n, k, _, p, seconds in samples:
        grouped[n, k, p].append(float(seconds))
    medians = {case: statistics.median(times) for case, times in grouped.items()}

    summary = {}
    for (n, k, p), times in sorted(grouped.items()):
        q1, _, q3 = statistics.quantiles(times, n=4, method="inclusive")
        median = medians[n, k, p]
        speedup = medians[n, k, 1] / median
        summary[n, k, p] = {
            "n": n, "k": k, "elements": n * k, "workers": p, "samples": len(times),
            "median_s": median, "q1_s": q1, "q3_s": q3,
            "speedup": speedup, "efficiency": speedup / p,
        }
    return summary


def write_environment(output, compiler, cflags):
    os_info = platform.freedesktop_os_release()
    cpu_info = Path("/proc/cpuinfo").read_text()
    cpu = re.search(r"^model name\s*:\s*(.+)$", cpu_info, re.MULTILINE)
    compiler_version = subprocess.check_output(
        [*shlex.split(compiler), "--version"], text=True,
    ).splitlines()[0]
    libc_name, libc_version = platform.libc_ver()
    output.write_text(
        f"Run started (UTC): {datetime.now(timezone.utc).isoformat(timespec='seconds')}\n"
        f"CPU: {cpu[1] if cpu else platform.machine()}\n"
        f"Logical CPUs available to the process: {len(os.sched_getaffinity(0))}\n"
        f"OS: {os_info['PRETTY_NAME']}\n"
        f"Kernel: {platform.release()} ({platform.machine()})\n"
        f"C library: {libc_name} {libc_version}\n"
        f"Compiler: {compiler_version}\n"
        f"Compiler and link flags: {cflags}\n"
        f"Python: {platform.python_version()}\n"
        f"Matplotlib: {matplotlib.__version__}\n"
        f"Protocol: 1 warm-up and {ROUNDS} measured runs per case\n"
        f"Workload order seed: {ORDER_SEED}\n"
    )


def runtime_line(ax, x, records, *, color, marker, label):
    median = [1000 * r["median_s"] for r in records]
    iqr = ([1000 * (r["median_s"] - r["q1_s"]) for r in records],
           [1000 * (r["q3_s"] - r["median_s"]) for r in records])
    ax.errorbar(x, median, yerr=iqr, label=label, color=color, marker=marker,
                linewidth=1.5, markersize=4, capsize=2, elinewidth=0.8)


def plot_scaling(summary, output):
    fig, axes = plt.subplots(1, 3, figsize=(13.2, 4.7), layout="constrained")
    runtime, speedup, efficiency = axes
    for (n, k), color, marker in zip(SIZE_SWEEP, COLORS, MARKERS):
        records = [summary[n, k, p] for p in WORKERS]
        style = dict(color=color, marker=marker, label=f"k = {k:,}")
        runtime_line(runtime, WORKERS, records, **style)
        speedup.plot(WORKERS, [r["speedup"] for r in records], **style)
        efficiency.plot(WORKERS, [r["efficiency"] for r in records], **style)

    speedup.plot(WORKERS, WORKERS, "--", color="#626970", label="Ideal linear")
    efficiency.axhline(1, linestyle="--", color="#626970", linewidth=1)
    speedup.set_ylim(bottom=0)
    efficiency.set_ylim(bottom=0)
    efficiency.yaxis.set_major_formatter(PercentFormatter(1.0))
    runtime.set_yscale("log")
    handles, labels = runtime.get_legend_handles_labels()
    fig.legend(handles, labels, loc="outside lower center", ncols=len(labels),
               title="Elements per subarray")
    speedup.legend(handles=speedup.lines[-1:], loc="upper left")

    for ax, title, ylabel in zip(axes, ("Execution time", "Speedup", "Parallel efficiency"),
                                 ("Median time (ms)", "Speedup (×)", "Efficiency")):
        ax.set(title=title, xlabel="Worker threads", ylabel=ylabel)
        ax.set_xticks(WORKERS)
    fig.suptitle("Scaling at 32 subarrays", fontweight="bold")
    fig.savefig(output / "scaling.png", dpi=200)
    plt.close(fig)


def plot_workloads(summary, output):
    fig, axes = plt.subplots(1, 2, figsize=(9.6, 4.5), layout="constrained")
    for ax, workloads, title in zip(axes, (SIZE_SWEEP, FIXED_TOTAL),
                                     ("Fixed subarray count (n = 32)",
                                      "Fixed input size (n × k = 65,536)")):
        sizes = [k for _, k in workloads]
        for p, color, marker in zip((1, 4, 8, 16, 24), COLORS, MARKERS):
            records = [summary[n, k, p] for n, k in workloads]
            runtime_line(ax, sizes, records, color=color, marker=marker, label=str(p))
        ax.set(title=title, xlabel="Elements per subarray (k)", ylabel="Median time (ms)")
        ax.set_xscale("log", base=2)
        ax.set_yscale("log")
        ax.yaxis.set_major_locator(LogLocator(base=10, subs=(1, 2, 5)))
        ax.yaxis.set_major_formatter(FuncFormatter(lambda value, _: f"{value:g}"))
        ax.tick_params(axis="y", which="minor", labelleft=False)
        ax.set_xticks(sizes, [f"{k:,}" for k in sizes])
    axes[0].legend(title="Workers")
    fig.suptitle("How subarray size changes sorting time", fontweight="bold")
    fig.savefig(output / "workloads.png", dpi=200)
    plt.close(fig)


def main():
    parser = argparse.ArgumentParser(description="Measure tsort and plot its scaling.")
    parser.add_argument("--binary", type=Path, default=Path("build/tsort-bench"))
    parser.add_argument("--output", type=Path, default=Path("build/benchmark"))
    parser.add_argument("--compiler", default="cc")
    parser.add_argument("--cflags", default="unspecified")
    parser.add_argument("--from-csv", type=Path, help="Replot existing raw samples")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    plt.switch_backend("Agg")

    if args.from_csv:
        with args.from_csv.open(newline="") as file:
            reader = csv.DictReader(file)
            if tuple(reader.fieldnames or ()) != RAW_FIELDS:
                parser.error("--from-csv requires a samples.csv file from this benchmark")
            samples = [(*map(int, (row[key] for key in RAW_FIELDS[:-1])), row["seconds"])
                       for row in reader]
    else:
        write_environment(args.output / "environment.txt", args.compiler, args.cflags)
        samples = collect(args.binary.resolve())
        with (args.output / "samples.csv").open("w", newline="") as file:
            writer = csv.writer(file, lineterminator="\n")
            writer.writerow(RAW_FIELDS)
            writer.writerows(samples)

    summary = summarize(samples)
    with (args.output / "summary.csv").open("w", newline="") as file:
        writer = csv.DictWriter(file, SUMMARY_FIELDS, lineterminator="\n")
        writer.writeheader()
        writer.writerows(summary.values())

    plt.rcParams.update({
        "font.size": 10,
        "axes.spines.top": False,
        "axes.spines.right": False,
        "axes.grid": True,
        "axes.axisbelow": True,
        "grid.color": "#DEE3E8",
        "legend.frameon": False,
        "lines.markersize": 4,
        "savefig.facecolor": "white",
    })
    plot_scaling(summary, args.output)
    plot_workloads(summary, args.output)


if __name__ == "__main__":
    main()
