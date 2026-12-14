# Operating Systems Lab 3 — POSIX threads

Task 1 includes a pthread creation and join demo and a parallel sorting program. The sorter assigns subarrays to worker threads and merges the sorted subarrays on the main thread.

## Layout

- [`task_1/src/`](task_1/src/) contains both C programs. `tsort.c` handles input, timing, and validation, while `parallel_sort.c` contains the worker and merge logic.
- [`task_1/benchmark.py`](task_1/benchmark.py) measures median runtime and speedup for 1, 2, 4, and 8 worker threads.
- [`task_1/report/`](task_1/report/) contains the original [analysis](task_1/report/report.md), [CSV](task_1/report/benchmark_results.csv), and plots.
- `build/` holds local executables and fresh benchmark output and is ignored by Git.

## Build and run

From the project root on Linux, with `make` and a C compiler installed, run the following.

```sh
make
./build/threads
./build/tsort 5 100 2
```

`tsort` takes the number of subarrays, the elements per subarray, and the number of worker threads, in that order. `make clean` removes the two compiled executables.

VS Code provides launch configurations for both programs using GDB and the C/C++ extension.

## Run the benchmark

```sh
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements.txt
make benchmark PYTHON=.venv/bin/python
```

Use Python 3.11 or newer. Each run writes `benchmark_results.csv`, `execution_time.png`, and `speedup.png` to `build/benchmark/`.
