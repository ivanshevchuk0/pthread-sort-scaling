#include "parallel_sort.h"

#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void bubble_sort(unsigned int *array, size_t arr_total) {
  if (arr_total < 2)
    return;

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

static void merge_subarrays(const unsigned int *array, unsigned int *result,
                            size_t n, size_t k) {
  // physically we have one continuous array in memory
  size_t *positions =
      calloc(n, sizeof(size_t)); // allocates memory for an array of elements,
                                 // initializes all allocated bytes to zero, and
                                 // returns a pointer to the memory block

  if (positions == NULL) {
    fprintf(stderr, "Memory allocation failed!\n");
    exit(1);
  }

  for (size_t i = 0; i < n * k; ++i) {
    size_t min_index =
        n; // which subarray currently contains the smallest available number

    for (size_t j = 0; j < n; ++j) {

      // Skip exhausted subarrays
      if (positions[j] >= k) {
        continue;
      }

      // Find the subarray with the smallest available element
      if (min_index == n || array[j * k + positions[j]] <
                                array[min_index * k + positions[min_index]]) {

        min_index = j;
      } // array[j * k + positions[j]] simply gets the current available element
        // from subarray j
    }

    // Copy the smallest element into the resulting array
    result[i] = array[min_index * k + positions[min_index]];

    // Move to the next element of that subarray
    positions[min_index]++;
  }

  free(positions);
}

typedef struct {
  unsigned int *array;
  size_t n;
  size_t k;

  pthread_mutex_t mutex;
  pthread_cond_t cond; // Allows threads to notify each other

  int stop; // Tells workers that no further tasks will be assigned
  // stop = 0; // Continue working
  // stop = 1; // No more tasks
} SharedData;

typedef struct {
  SharedData *data;
  size_t subarray_index;

  int busy; // Indicates whether a worker has an unfinished assignment
  // busy = 0; // Worker is available
  // busy = 1; // Worker has an unfinished task
} WorkerData;

static void *worker(void *arg) {
  // printf("Worker is active!\n");
  WorkerData *worker_data = arg;
  SharedData *data = worker_data->data; // retrieves the address stored in the
                                        // shared member of worker_data

  while (1) {
    pthread_mutex_lock(&data->mutex);

    while (!worker_data->busy &&
           !data->stop) { // no assigned task and the program is still running
      pthread_cond_wait(&data->cond,
                        &data->mutex); // wait until another thread signals the
                                       // condition variable
    }

    if (data->stop && !worker_data->busy) {
      pthread_mutex_unlock(
          &data->mutex); // removing the lock from a shared resource
      return NULL;
    }

    size_t index = worker_data->subarray_index;

    pthread_mutex_unlock(&data->mutex);

    bubble_sort(data->array + index * data->k, data->k);

    pthread_mutex_lock(&data->mutex);

    worker_data->busy = 0;

    pthread_cond_broadcast(&data->cond); // wake up

    pthread_mutex_unlock(&data->mutex); // allows other threads to acquire it
  }
}

int parallel_sort(unsigned int *array, unsigned int *result, size_t n, size_t k,
                  size_t t) {
  SharedData data;
  data.array = array;
  data.n = n;
  data.k = k;

  if (t > SIZE_MAX / sizeof(WorkerData)) {
    fprintf(stderr, "Out of the range! ");
    return 1;
  }
  WorkerData *workers = malloc(t * sizeof(WorkerData));
  if (workers == NULL) {
    fprintf(stderr, "Memory allocation failed!\n");
    free(workers);
    return 1;
  }

  // workers - threads
  if (t > SIZE_MAX / sizeof(pthread_t)) {
    fprintf(stderr, "Out of the range! ");
    free(workers);
    return 1;
  }
  pthread_t *threads = malloc(t * sizeof(pthread_t));
  if (threads == NULL) {
    fprintf(stderr, "Memory allocation failed!\n");
    free(workers);
    return 1;
  }

  int status = pthread_mutex_init(&data.mutex, NULL);

  if (status != 0) {
    fprintf(stderr, "Mutex initialization failed: %s\n", strerror(status));

    free(workers);
    free(threads);
    return 1;
  }

  data.stop = 0;

  status = pthread_cond_init(&data.cond, NULL);

  if (status != 0) {
    fprintf(stderr, "Condition initialization failed: %s\n", strerror(status));

    pthread_mutex_destroy(&data.mutex);
    free(workers);
    free(threads);
    return 1;
  }

  size_t counter = 0; // counts the number of threads
  for (size_t i = 0; i < t; ++i) {
    workers[i].data = &data;
    workers[i].subarray_index = 0;
    workers[i].busy = 0;

    int status = pthread_create(&threads[i], NULL, worker, &workers[i]);
    if (status != 0) {
      fprintf(stderr, "Error occurred: %s\n", strerror(status));
      // Notify workers to terminate
      pthread_mutex_lock(&data.mutex);
      data.stop = 1;
      pthread_cond_broadcast(&data.cond);
      pthread_mutex_unlock(&data.mutex);

      // if one thread has failed, we need to join other that was successfully
      // created
      for (size_t j = 0; j < counter; ++j) {
        int status = pthread_join(threads[j], NULL);
        if (status != 0) {
          fprintf(stderr, "Error occurred: %s\n", strerror(status));
          // if join fails we cannot guarantee that the worker has finished
          // accessing the array
          exit(EXIT_FAILURE);
        }
      }
      pthread_cond_destroy(&data.cond);
      pthread_mutex_destroy(&data.mutex);

      free(workers);
      free(threads);

      return 1;
    }
    counter++;
  }

  size_t next_subarray = 0;

  pthread_mutex_lock(&data.mutex);

  while (next_subarray < n) {
    int assigned = 0;

    for (size_t i = 0; i < t && next_subarray < n; ++i) {
      if (!workers[i].busy) {
        // assign a task
        workers[i].subarray_index = next_subarray;
        workers[i].busy = 1;

        next_subarray++;
        assigned = 1;
      }
    }

    if (assigned) {
      pthread_cond_broadcast(&data.cond);
    } else {
      pthread_cond_wait(&data.cond, &data.mutex);
    }
  }

  data.stop = 1;

  pthread_cond_broadcast(&data.cond);
  pthread_mutex_unlock(&data.mutex);

  for (size_t i = 0; i < t; ++i) {
    int status = pthread_join(threads[i], NULL);
    if (status != 0) {
      fprintf(stderr, "Error occurred: %s\n", strerror(status));
      exit(EXIT_FAILURE);
    }
  }

  pthread_cond_destroy(&data.cond);
  pthread_mutex_destroy(&data.mutex);

  merge_subarrays(array, result, n, k);

  free(workers);
  free(threads);

  return 0;
}
