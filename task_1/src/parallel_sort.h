#ifndef PARALLEL_SORT_H
#define PARALLEL_SORT_H

#include <stddef.h>

/* Sort each of the n subarrays in place, then merge into result (n * k elements). */
int parallel_sort(unsigned int *array, unsigned int *result, size_t n, size_t k,
                  size_t t);

#endif
