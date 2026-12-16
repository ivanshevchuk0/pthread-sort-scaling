#include "parallel_sort.h"

#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int compare_uint(const void *a, const void *b) {
    unsigned int x = *(const unsigned int *)a;
    unsigned int y = *(const unsigned int *)b;

    return (x > y) - (x < y);
}

static uint32_t next_random(uint32_t *state) {
    *state ^= *state << 13;
    *state ^= *state >> 17;
    *state ^= *state << 5;

    return *state;
}

static int compare_pair(size_t n, size_t k, size_t t,
                        unsigned round, int record,
                        int edge_case) {
    size_t total = n * k;
    size_t bytes = total * sizeof(unsigned int);

    unsigned int *input = malloc(bytes);
    unsigned int *working = malloc(bytes);
    unsigned int *output = malloc(bytes);
    unsigned int *reference = malloc(bytes);

    int status = 1;

    if (!input || !working || !output || !reference) {
        fprintf(stderr, "Allocation failed\n");
        goto cleanup;
    }

    uint32_t seed = 123456789u + round;
    uint32_t state = seed;

    for (size_t i = 0; i < total; ++i) {
        if (edge_case) {
            unsigned int values[] = {UINT_MAX, 0, 7, 7, 1};
            input[i] = values[i % 5];
        } else {
            input[i] = next_random(&state);
        }
    }

    // Generate the reference result.
    memcpy(reference, input, bytes);
    qsort(reference, total, sizeof(*reference), compare_uint);

    // Alternate execution order to reduce measurement bias.
    for (unsigned j = 0; j < 2; ++j) {
        MergeAlgorithm algorithm =
            (round + j) % 2 ? MERGE_HEAP : MERGE_SCAN;

        memcpy(working, input, bytes);

        SortTimings timing;

        if (parallel_sort_profiled(
                working, output, n, k, t,
                algorithm, &timing) != 0 ||
            memcmp(output, reference, bytes) != 0) {
            fprintf(stderr, "Correctness failure\n");
            goto cleanup;
        }

        if (record) {
            printf("%zu,%zu,%zu,%u,%u,%s,%.6f,%.6f,%.6f\n",
                   n, k, t, round, (unsigned)seed,
                   algorithm == MERGE_SCAN ? "scan" : "heap",
                   timing.worker_ms,
                   timing.merge_ms,
                   timing.total_ms);
        }
    }

    status = 0;

cleanup:
    free(input);
    free(working);
    free(output);
    free(reference);

    return status;
}

int main(void) {
    // Correctness checks with edge cases.
    const size_t edges[][3] = {
        {1, 1, 4},
        {1, 8, 4},
        {8, 1, 2},
        {3, 5, 8},
        {7, 17, 3}
    };

    for (size_t i = 0; i < 5; ++i) {
        if (compare_pair(edges[i][0], edges[i][1],
                         edges[i][2], 0, 0, 1)) {
            return EXIT_FAILURE;
        }
    }

    fprintf(stderr, "All edge-case checks passed.\n");

    const size_t partitions[] = {16, 64, 256, 512};
    const size_t workers[] = {1, 8, 16};

    const unsigned repetitions = 7;

    printf("subarrays,elements_per_subarray,workers,"
           "round,seed,algorithm,worker_ms,merge_ms,total_ms\n");

    for (size_t i = 0; i < 4; ++i) {
        size_t n = partitions[i];
        size_t k = 65536 / n;

        for (size_t j = 0; j < 3; ++j) {
            size_t t = workers[j];

            // Warm-up.
            if (compare_pair(n, k, t, 0, 0, 0)) {
                return EXIT_FAILURE;
            }

            // Measured runs.
            for (unsigned round = 1;
                 round <= repetitions; ++round) {
                if (compare_pair(n, k, t, round, 1, 0)) {
                    return EXIT_FAILURE;
                }
            }

            fprintf(stderr,
                    "Completed %zu partitions, %zu workers\n",
                    n, t);
        }
    }

    return EXIT_SUCCESS;
}