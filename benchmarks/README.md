# Benchmark and verification notes

## Worker scaling with the scan merge

Each of the nine distinct `(n, k)` pairs runs with 1, 2, 4, 8, 12, 16, 20, and 24 workers.

| Sweep | Fixed | Varied |
| --- | --- | --- |
| Subarray size | 32 subarrays | 128, 512, 1,024, 2,048, and 4,096 elements per subarray |
| Partitioning | 65,536 total elements | 256, 512, 1,024, 2,048, and 4,096 elements per subarray |

The sweeps share the 32 × 2,048 case. The runner starts a fresh process for each case and runs one process at a time. It discards the first round and retains all nine subsequent rounds. Every round has the full case matrix, shuffled using seed 1729. The C program seeds `rand()` with 1 and sequences its two draws per element, so on the same C library a given input length uses the same values across worker counts and partitionings. The one-worker baseline still uses the pthread scheduler and the serial merge.

The run was unpinned with all 20 logical CPUs available and no CPU quota detected in the process’s cgroup hierarchy. The 24-worker setting exceeds the logical CPU count, and `p > n` can leave workers idle even before the CPU limit is reached. The laptop’s performance and efficiency cores differ, and SMT can put two worker threads on one performance core. The measurements do not separate those effects from dispatch, synchronization, or other system activity. The time whiskers span the 25th to 75th percentiles using inclusive quartiles. They describe run-to-run spread.

### Reproduce worker scaling

From the repository root, with Python 3.11 or newer and the dependencies installed, collect fresh data or render the saved data.

```sh
make benchmark PYTHON=.venv/bin/python

.venv/bin/python benchmarks/benchmark.py \
    --from-csv benchmarks/results/samples.csv \
    --output build/replotted
```

`results/samples.csv` records all 648 timed runs, including round number and execution order. `results/summary.csv` contains 72 cases with timings in seconds and efficiency as a fraction. The runtime figures display milliseconds. `results/environment.txt` records the software versions and build flags for the published run. The two PNGs are made from the same raw CSV.

## Merge comparison

[The C harness](merge_compare.c) holds the input at 65,536 unsigned integers. It visits 16, 64, 256 and 512 partitions in order, each with 1, 8 and 16 workers. Each configuration starts with one unrecorded scan/heap pair. Seven measured pairs give **4 × 3 × 7 × 2 = 168 timed runs** in one process. Both algorithms sort fresh copies of the same xorshift32 input (seed `123456789 + round`, rounds 1–7). Heap runs first on odd rounds and scan first on even rounds.

Each output, including warm-ups, must match a full-array `qsort` reference byte for byte. Five additional pairs cover singleton partitions, duplicates, zero, `UINT_MAX` and excess workers. Input generation, copying, reference sorting and validation fall outside the `CLOCK_MONOTONIC` interval. Worker time includes setup, dispatch, bubble sorting, joins and cleanup. Merge time includes allocation and release of merge state. Total time spans both phases.

### Results and Amdahl’s law

[Median times](results/merge_comparison/summary.csv) in milliseconds at 16 workers, computed independently for each phase from [seven samples per algorithm](results/merge_comparison/samples.csv). Speedups divide unrounded scan medians by heap medians.

| Partitions | Scan merge | Heap merge | Merge speedup | Scan total | Heap total | Total speedup |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 16 | 3.11 | 1.39 | 2.23× | 55.65 | 51.29 | 1.08× |
| 64 | 12.10 | 2.19 | 5.53× | 22.68 | 13.01 | 1.74× |
| 256 | 47.79 | 3.23 | 14.80× | 51.26 | 6.67 | 7.68× |
| 512 | 95.34 | 3.72 | **25.62×** | 99.59 | 8.16 | **12.21×** |

![Scan and heap median latencies at 16 workers on logarithmic axes](results/merge_comparison/merge_comparison.png)

At 512 partitions, the scan merge accounts for approximately `f = 95.338368 / 99.589230 = 95.73%` of baseline time. Holding other work constant, Amdahl’s law predicts `1 / ((1 − f) + f / 25.62) ≈ 12.49×`, with a **23.43×** limit if merging were free. The measured **12.21×** uses total medians directly. Worker times vary between runs and phase medians need not sum to the total median.

More partitions also reduce bubble-sort comparisons, so only comparisons at fixed partition and worker counts isolate the algorithm change. Seven pairs, fixed configuration order and one input size limit generalization. Alternation leaves one extra heap-first round. The [environment log](results/environment.txt) documents the original scaling study only (Core i7-12700H, 20 logical CPUs, Ubuntu 24.04.3, Linux 7.0.0-44-generic, glibc 2.39, GCC 13.3.0, Python 3.12.3, Matplotlib 3.11.2). The comparison has no separate host or affinity log.

### Reproduce the comparison

Run from the repository root with Python 3.11+ and GCC. The [analysis script](merge_compare.py) uses a fixed relative directory. Running it inside a fresh directory keeps the published CSVs and PNG intact.

```sh
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements.txt
mkdir -p build
root=$PWD
work=$(mktemp -d "$root/build/merge.XXXXXX")
out="$work/benchmarks/results/merge_comparison"
mkdir -p "$out"
cc -std=c17 -O2 -Wall -Wextra -Wpedantic -pthread -Isrc \
    src/parallel_sort.c benchmarks/merge_compare.c -o "$work/merge_compare"
"$work/merge_compare" > "$out/samples.csv" &&
    (cd "$work" && MPLBACKEND=Agg "$root/.venv/bin/python" "$root/benchmarks/merge_compare.py")
```

To regenerate the published summary and plot from saved samples, run this after installing dependencies.

```sh
root=$PWD
mkdir -p build
work=$(mktemp -d "$root/build/replot.XXXXXX")
out="$work/benchmarks/results/merge_comparison"
mkdir -p "$out"
cp benchmarks/results/merge_comparison/samples.csv "$out/"
(cd "$work" && MPLBACKEND=Agg "$root/.venv/bin/python" "$root/benchmarks/merge_compare.py")
diff -u benchmarks/results/merge_comparison/summary.csv "$out/summary.csv"
```

## Verification

The dispatcher assigns each index once, and the worker keeps its slot busy until it finishes that subarray. These changes and reads are made under the same mutex. A worker that wakes after shutdown still finishes its assigned work. The main thread joins every created worker before freeing worker state or reading the sorted subarrays. If thread creation fails partway, it wakes and joins only the workers it successfully started. A failed merge allocation returns an error so the caller can release both arrays. Unexpected synchronization failures end the process because shared state may still be in use.

`make test` exercises exact comparisons against `qsort` in C, plus CLI output, checksum, usage, invalid number, and overflow checks in Python. These commands use separate build directories for sanitizer runs.

```sh
ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 \
    make BUILD_DIR=build/sanitize CC=clang \
    CFLAGS='-std=c17 -O1 -g -Wall -Wextra -Wpedantic -fsanitize=address,undefined -fno-omit-frame-pointer' test

make BUILD_DIR=build/tsan CC=clang \
    CFLAGS='-std=c17 -O1 -g -Wall -Wextra -Wpedantic -fsanitize=thread' build/tsan/test_sort
./build/tsan/test_sort
```
