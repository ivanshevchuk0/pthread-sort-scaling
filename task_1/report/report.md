### Performance analysis

The experiments were conducted on an Intel Core i7-12700H processor with 14 physical cores and 20 logical processors. Each configuration was executed five times using identical initial input data, and the median execution time was used for performance comparison.

The results demonstrate that increasing the number of worker threads reduces execution time for all tested configurations. The highest observed speedup was approximately 5.22 for n = 20, k = 4000 and t = 8.

The measured speedup is lower than the ideal linear speedup because of thread creation overhead, synchronization, task distribution and sequential merging performed by the main thread.

Configurations with larger subarrays benefit more from parallelization because bubble sort requires more computation per assigned task, reducing the relative impact of thread management overhead. Furthermore, having fewer subarrays reduces the computational cost of the merging procedure.

Although the processor provides 20 logical processors, the experiment tested up to eight worker threads. Consequently, the results do not establish the maximum achievable speedup or the effects of oversubscription.