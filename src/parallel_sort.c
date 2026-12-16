#define _POSIX_C_SOURCE 200809L

#include "parallel_sort.h"

#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static double monotonic_ms(void) {
  struct timespec time;

  if (clock_gettime(CLOCK_MONOTONIC, &time) != 0) {
    perror("clock_gettime");
    exit(EXIT_FAILURE);
  }

  return time.tv_sec * 1000.0 + time.tv_nsec / 1000000.0;
}

static void bubble_sort(unsigned int *array, size_t arr_total) {
  if (arr_total < 2) {
    return;
  }

  for (size_t i = 0; i < arr_total - 1; ++i) {
    for (size_t j = 0; j < arr_total - i - 1; ++j) {
      if (array[j] > array[j + 1]) {
        unsigned int temp = array[j];
        array[j] = array[j + 1];
        array[j + 1] = temp;
      }
    }
  }
}

static int merge_subarrays(const unsigned int *array, unsigned int *result,
                           size_t n, size_t k) {
  size_t *positions = calloc(n, sizeof(*positions));
  if (positions == NULL) {
    fprintf(stderr, "Could not allocate merge positions\n");
    return 1;
  }

  for (size_t i = 0; i < n * k; ++i) {
    size_t min_index = n;

    for (size_t j = 0; j < n; ++j) {
      if (positions[j] >= k) {
        continue;
      }

      if (min_index == n || array[j * k + positions[j]] <
                                array[min_index * k + positions[min_index]]) {
        min_index = j;
      }
    }

    result[i] = array[min_index * k + positions[min_index]];
    positions[min_index]++;
  }

  free(positions);
  return 0;
}

typedef struct {
  size_t index;
  size_t end;
} MergeEntry;

// restoring the min-heap property
static void sift_down(MergeEntry *heap, size_t count, size_t root,
                      const unsigned int *array) {
  while (root < count / 2) { // Nodes from count / 2 onward are leaves
    // Left child: 2 * root + 1
    // Right child: 2 * root + 2
    // Parent: (root - 1) / 2 for non-root nodes
    size_t child = 2 * root + 1;

    if (child + 1 < count &&
        array[heap[child + 1].index] < array[heap[child].index]) {
      ++child;
    }

    if (array[heap[root].index] <= array[heap[child].index]) {
      break;
    }

    MergeEntry temp = heap[root];
    heap[root] = heap[child];
    heap[child] = temp;

    root = child;
  }
}

// complexity of merge O(N *(log n))
static int merge_heap(const unsigned int *array, unsigned int *result, size_t n,
                      size_t k) {
  if (n > SIZE_MAX / sizeof(MergeEntry)) {
    return 1;
  }

  MergeEntry *heap = malloc(n * sizeof(*heap));

  if (heap == NULL) {
    return 1;
  }

  // initialize each subarray (heap entries)
  for (size_t j = 0; j < n; ++j) {
    heap[j] = (MergeEntry){.index = j * k, .end = (j + 1) * k};
  }

  // build min-heap bottom-up (smallest element becomes the root)
  for (size_t j = n / 2; j > 0; --j) {
    sift_down(heap, n, j - 1, array);
  }

  size_t count = n;

  // extract elements in ascending order
  for (size_t i = 0; i < n * k; ++i) {
    result[i] = array[heap[0].index++];

    if (heap[0].index == heap[0].end) {
      heap[0] = heap[--count];
    }

    if (count > 0) {
      sift_down(heap, count, 0, array);
    }
  }

  free(heap);
  return 0;
}

typedef struct {
  unsigned int *array;
  size_t k;

  pthread_mutex_t mutex;
  pthread_cond_t cond;
  int stop;
} SharedData;

typedef struct {
  SharedData *data;
  size_t subarray_index;

  int busy;
} WorkerData;

static void check_pthread(int status, const char *operation) {
  if (status != 0) {
    // After a synchronization failure, workers may still be using shared
    // memory.
    fprintf(stderr, "%s: %s\n", operation, strerror(status));
    exit(EXIT_FAILURE);
  }
}

static void *worker(void *arg) {
  WorkerData *worker_data = arg;
  SharedData *data = worker_data->data;

  while (1) {
    check_pthread(pthread_mutex_lock(&data->mutex), "pthread_mutex_lock");

    while (!worker_data->busy && !data->stop) {
      check_pthread(pthread_cond_wait(&data->cond, &data->mutex),
                    "pthread_cond_wait");
    }

    if (data->stop && !worker_data->busy) {
      check_pthread(pthread_mutex_unlock(&data->mutex), "pthread_mutex_unlock");
      return NULL;
    }

    size_t index = worker_data->subarray_index;

    check_pthread(pthread_mutex_unlock(&data->mutex), "pthread_mutex_unlock");

    bubble_sort(data->array + index * data->k, data->k);

    check_pthread(pthread_mutex_lock(&data->mutex), "pthread_mutex_lock");

    worker_data->busy = 0;

    check_pthread(pthread_cond_broadcast(&data->cond),
                  "pthread_cond_broadcast");
    check_pthread(pthread_mutex_unlock(&data->mutex), "pthread_mutex_unlock");
  }
}

int parallel_sort_profiled(unsigned int *array, unsigned int *result, size_t n,
                           size_t k, size_t t, MergeAlgorithm algorithm,
                           SortTimings *timings) {
  double start = timings ? monotonic_ms() : 0.0;
  if (t == 0 || t > SIZE_MAX / sizeof(WorkerData) ||
      t > SIZE_MAX / sizeof(pthread_t)) {
    fprintf(stderr, "Worker count out of range\n");
    return 1;
  }

  WorkerData *workers = malloc(t * sizeof(*workers));
  pthread_t *threads = malloc(t * sizeof(*threads));
  if (workers == NULL || threads == NULL) {
    fprintf(stderr, "Could not allocate worker state\n");
    free(workers);
    free(threads);
    return 1;
  }

  SharedData data = {.array = array, .k = k, .stop = 0};
  int status = pthread_mutex_init(&data.mutex, NULL);
  if (status != 0) {
    fprintf(stderr, "pthread_mutex_init: %s\n", strerror(status));
    free(workers);
    free(threads);
    return 1;
  }

  status = pthread_cond_init(&data.cond, NULL);
  if (status != 0) {
    fprintf(stderr, "pthread_cond_init: %s\n", strerror(status));
    check_pthread(pthread_mutex_destroy(&data.mutex), "pthread_mutex_destroy");
    free(workers);
    free(threads);
    return 1;
  }

  size_t created = 0;
  for (; created < t; ++created) {
    workers[created] = (WorkerData){.data = &data};
    status = pthread_create(&threads[created], NULL, worker, &workers[created]);
    if (status != 0) {
      fprintf(stderr, "pthread_create: %s\n", strerror(status));
      break;
    }
  }

  check_pthread(pthread_mutex_lock(&data.mutex), "pthread_mutex_lock");
  if (created == t) {
    size_t next_subarray = 0;
    while (next_subarray < n) {
      int assigned = 0;
      for (size_t i = 0; i < t && next_subarray < n; ++i) {
        if (!workers[i].busy) {
          workers[i].subarray_index = next_subarray++;
          workers[i].busy = 1;
          assigned = 1;
        }
      }

      if (assigned) {
        check_pthread(pthread_cond_broadcast(&data.cond),
                      "pthread_cond_broadcast");
      } else {
        check_pthread(pthread_cond_wait(&data.cond, &data.mutex),
                      "pthread_cond_wait");
      }
    }
  }

  // Workers finish any assigned subarray before honoring stop.
  data.stop = 1;
  check_pthread(pthread_cond_broadcast(&data.cond), "pthread_cond_broadcast");
  check_pthread(pthread_mutex_unlock(&data.mutex), "pthread_mutex_unlock");

  for (size_t i = 0; i < created; ++i) {
    check_pthread(pthread_join(threads[i], NULL), "pthread_join");
  }

  check_pthread(pthread_cond_destroy(&data.cond), "pthread_cond_destroy");
  check_pthread(pthread_mutex_destroy(&data.mutex), "pthread_mutex_destroy");
  free(workers);
  free(threads);

  double merge_start = timings ? monotonic_ms() : 0.0;

  int status_merge;

  if (algorithm == MERGE_HEAP) {
    status_merge = merge_heap(array, result, n, k);
  } else {
    status_merge = merge_subarrays(array, result, n, k);
  }

  if (timings) {
    double end = monotonic_ms();

    timings->worker_ms = merge_start - start;
    timings->merge_ms = end - merge_start;
    timings->total_ms = end - start;
  }

  return status_merge;
}

int parallel_sort(unsigned int *array,
                  unsigned int *result,
                  size_t n, size_t k, size_t t) {
    return parallel_sort_profiled(
        array, result, n, k, t, MERGE_SCAN, NULL
    );
}
