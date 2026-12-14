# Benchmark and verification notes

Each of the nine distinct `(n, k)` pairs runs with 1, 2, 4, 8, 12, 16, 20, and 24 workers.

| Sweep | Fixed | Varied |
| --- | --- | --- |
| Subarray size | 32 subarrays | 128, 512, 1,024, 2,048, and 4,096 elements per subarray |
| Partitioning | 65,536 total elements | 256, 512, 1,024, 2,048, and 4,096 elements per subarray |

The sweeps share the 32 × 2,048 case. The runner starts a fresh process for each case and runs one process at a time. It discards the first round and retains all nine subsequent rounds. Every round has the full case matrix, shuffled using seed 1729. The C program seeds `rand()` with 1 and sequences its two draws per element, so on the same C library a given input length uses the same values across worker counts and partitionings. The one-worker baseline still uses the pthread scheduler and the serial merge.

The run was unpinned with all 20 logical CPUs available and no CPU quota detected in the process’s cgroup hierarchy. The 24-worker setting exceeds the logical CPU count, and `p > n` can leave workers idle even before the CPU limit is reached. The laptop’s performance and efficiency cores differ, and SMT can put two worker threads on one performance core. The measurements do not separate those effects from dispatch, synchronization, or other system activity. The time whiskers span the 25th to 75th percentiles using inclusive quartiles. They describe run-to-run spread.

## Reproduce

From the repository root, with Python 3.11 or newer and the dependencies installed, collect fresh data or render the saved data.

```sh
make benchmark PYTHON=.venv/bin/python

.venv/bin/python task_1/benchmarks/benchmark.py \
    --from-csv task_1/benchmarks/results/samples.csv \
    --output build/replotted
```

`results/samples.csv` records all 648 timed runs, including round number and execution order. `results/summary.csv` contains 72 cases with timings in seconds and efficiency as a fraction. The runtime figures display milliseconds. `results/environment.txt` records the software versions and build flags for the published run. The two PNGs are made from the same raw CSV.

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
