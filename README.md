# An Experimental Study of Parallel Bubble Sort with POSIX Threads

*Effects of Worker Count and Workload Partitioning on Performance*

I wrote tsort to see how much parallelism helps when the sorting work can be split into independent pieces and the final merge still runs on one thread. It generates `n × k` unsigned integers, sorts each of the `n` subarrays with bubble sort, then merges them into a single sorted array. Bubble sort makes it easy to vary the amount of work per assignment by changing `k`.

```text
Main thread assigns the next subarray to a free worker
    ├── Worker 1  bubble sort A[0:k], then take another assignment
    ├── Worker 2  bubble sort A[k:2k], then take another assignment
    └── Worker …  bubble sort its own range
Main thread joins the workers, then merges the sorted ranges
```

A mutex protects the assignment state and the shutdown flag. Workers wait on a condition variable in a loop and release the mutex before sorting their own range. The bubble sorts take `n × k × (k − 1) / 2` comparisons in total. The default serial merge scans all `n` subarrays for each output element, so it takes Θ(`n²k`) time. The arrays, merge positions, and worker state use O(`nk + n + p`) space, plus the stacks of the `p` worker threads.

## Build and test

Build on Linux with a C compiler and GNU Make. The tests also need Python.

```sh
make
./build/tsort 32 1024 8
make test
```

The arguments are the subarray count, the elements per subarray, and the worker count. The CLI shows a sample of the input and result, checks ascending order and compares XOR checksums. XOR can miss changes to the input multiset. The tests compare the full output element by element with a `qsort` reference, including duplicates, extreme values and more workers than subarrays. They also cover invalid arguments and integer overflow.

## Worker scaling with the scan merge

I used nine workloads spanning 4,096 to 131,072 elements and eight worker counts from 1 to 24. Each case ran once as a warm-up and nine times for measurement. Case order was shuffled in each round. The monotonic timer covers worker setup, dispatch, sorting, joins, and the merge. Input generation, output, and validation are outside the timed interval. The plots show median time with interquartile ranges. Speedup is `T(1) / T(p)` and efficiency is `speedup / p`, using each workload’s one-worker median as its baseline.

The run used an Intel Core i7-12700H with 6 performance cores, 8 efficiency cores, and 20 logical CPUs, on Ubuntu 24.04.3 LTS. The benchmark binary was built with GCC 13.3.0 and `-std=c17 -O2 -Wall -Wextra -Wpedantic -pthread`. [CPU specifications](https://www.intel.com/content/www/us/en/products/sku/132228/intel-core-i712700h-processor-24m-cache-up-to-4-70-ghz/specifications.html) · [Run environment](benchmarks/results/environment.txt)

```sh
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements.txt
make benchmark PYTHON=.venv/bin/python
```

Fresh runs write to `build/benchmark/`. The saved samples can also be used to regenerate the figures. [Reproduction commands](benchmarks/README.md) · [Raw samples](benchmarks/results/samples.csv) · [Summary](benchmarks/results/summary.csv)

### Results

![Three panels showing median runtime, speedup against an ideal linear reference, and efficiency for 32 subarrays across eight worker counts](benchmarks/results/scaling.png)

The fastest median for the smallest workload (32 × 128) was **1.19 ms at 4 workers**, a **1.73×** speedup. At 24 workers it took 1.50 ms. The largest measured speedup was **7.51×** for 16 × 4,096 at 20 requested workers (388.21 ms to 51.66 ms, **37.6% efficiency**). Only 16 workers can have a subarray to sort in that case. For 32 × 4,096, the 16- and 24-worker medians were almost identical (108.84 and 108.74 ms), with overlapping interquartile ranges.

![Median sort time versus subarray size at a fixed subarray count and a fixed total input size](benchmarks/results/workloads.png)

At a fixed 65,536 elements and 16 workers, 64 subarrays of 1,024 elements took **24.40 ms**, compared with **51.63 ms** for 256 × 256 and **55.14 ms** for 16 × 4,096. Changing the split changes both the bubble-sort work and the number of ranges the merge scans.

The serial merge puts a ceiling on speedup under Amdahl’s law. Thread creation, wakeups, and a final batch with idle workers can also reduce the gains from adding threads. The timings cover the whole routine, so they cannot isolate those costs. The run did not pin workers or measure CPU placement, frequency, or time spent in each phase. [Amdahl’s 1967 paper](https://www.cs.cmu.edu/~18742/papers/Amdahl1967.pdf)

## Scan versus heap merge

**Citable benchmark dataset.** Shevchuk, Ivan (2026). *Paired timings for scan and min-heap merges in a POSIX-threaded integer sorter* (v1.0). Zenodo. [DOI: 10.5281/zenodo.25395847](https://doi.org/10.5281/zenodo.25395847). CC BY 4.0 applies to the deposited data and documentation. [Technical case study](https://ivanshevchuk.dev/projects/pthread-sort-scaling/).

With **512 partitions of 128 elements and 16 workers**, a min-heap reduced median merge time from **95.34 to 3.72 ms (25.62×)** and end-to-end sort time from **99.59 to 8.16 ms (12.21×)**. These ratios compare algorithms at the same worker count. The CLI and the original scaling study use the scan merge.

For `N = nk` elements, scanning all `n` partition heads per output costs Θ(`Nn`). The heap tracks one head per active partition. Building it takes O(`n`) and restoring it after each output takes O(`log n`), giving O(`N log n`) time for `n ≥ 2`. Both merges are serial and use O(`n`) auxiliary space.

![Median merge and end-to-end times at 16 workers for 65,536 elements split into 16 to 512 partitions](benchmarks/results/merge_comparison/merge_comparison.png)

Across **168 timed runs**, the benefit depended on partitioning. At 16 partitions and 16 workers, the merge sped up 2.23× but the full sort gained only 1.08× because workers still spent most of the time sorting. [Methods, Amdahl’s law and reproduction](benchmarks/README.md#merge-comparison) · [Raw samples](benchmarks/results/merge_comparison/samples.csv) · [Medians](benchmarks/results/merge_comparison/summary.csv)
