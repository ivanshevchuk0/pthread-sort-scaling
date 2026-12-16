#ifndef PARALLEL_SORT_H
#define PARALLEL_SORT_H

#include <stddef.h>

/*
 * Sort n subarrays of k elements using t workers, then merge into result.
 * The caller provides positive n and k and two nonoverlapping n * k buffers.
 * Returns zero on success and nonzero on recoverable setup or allocation errors.
 */
int parallel_sort(unsigned int *array, unsigned int *result, size_t n, size_t k,
                  size_t t);


typedef enum {
    MERGE_SCAN,
    MERGE_HEAP
} MergeAlgorithm;

typedef struct {
    double worker_ms;
    double merge_ms;
    double total_ms;
} SortTimings;

int parallel_sort_profiled(unsigned int *array,
                           unsigned int *result,
                           size_t n, size_t k, size_t t,
                           MergeAlgorithm algorithm,
                           SortTimings *timings);
#endif
