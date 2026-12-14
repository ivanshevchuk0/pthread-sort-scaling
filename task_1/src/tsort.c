#define _POSIX_C_SOURCE 200809L

#include "parallel_sort.h"

#include <ctype.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static size_t positive_parse(const char *str) {
  if (*str == '\0') {
    fprintf(stderr, "Invalid number\n");
    exit(EXIT_FAILURE);
  }

  for (const char *p = str; *p != '\0'; ++p) {
    if (!isdigit((unsigned char)*p)) {
      fprintf(stderr, "Invalid number: %s\n", str);
      exit(EXIT_FAILURE);
    }
  }

  errno = 0;
  unsigned long long value = strtoull(str, NULL, 10);
  if (errno == ERANGE || value > SIZE_MAX || value == 0) {
    fprintf(stderr, "Invalid number: %s\n", str);
    exit(EXIT_FAILURE);
  }
  return (size_t)value;
}

static void print_array(const unsigned int *array, size_t arr_total) {
  for (size_t i = 0; i < arr_total; ++i) {
    if (i == 10 && arr_total > 20) {
      puts("...");
      i = arr_total - 10;
    }
    printf("%u\n", array[i]);
  }
}

static unsigned int calculate_checksum(const unsigned int *array,
                                       size_t arr_total) {
  unsigned int checksum = 0;
  for (size_t i = 0; i < arr_total; ++i) {
    checksum ^= array[i];
  }
  return checksum;
}

static int is_sorted(const unsigned int *array, size_t arr_total) {
  for (size_t i = 1; i < arr_total; ++i) {
    if (array[i - 1] > array[i]) {
      return 0;
    }
  }
  return 1;
}

static double timed_sort(unsigned int *array, unsigned int *result,
                         size_t n, size_t k, size_t t) {
  struct timespec start, end;

  if (clock_gettime(CLOCK_MONOTONIC, &start) != 0) {
    perror("clock_gettime");
    return -1.0;
  }

  if (parallel_sort(array, result, n, k, t) != 0) {
    return -1.0;
  }

  if (clock_gettime(CLOCK_MONOTONIC, &end) != 0) {
    perror("clock_gettime");
    return -1.0;
  }

  return (end.tv_sec - start.tv_sec) + (end.tv_nsec - start.tv_nsec) / 1e9;
}

int main(int argc, char *argv[]) {
  if (argc != 4) {
    fprintf(stderr, "Usage: %s <n> <k> <t>\n", argv[0]);
    return 1;
  }

  size_t n = positive_parse(argv[1]);
  size_t k = positive_parse(argv[2]);
  size_t t = positive_parse(argv[3]);

  if (n > SIZE_MAX / k) {
    fprintf(stderr, "Element count out of range\n");
    return 1;
  }
  size_t arr_total = n * k;
  if (arr_total > SIZE_MAX / sizeof(unsigned int)) {
    fprintf(stderr, "Array byte size out of range\n");
    return 1;
  }
  size_t bytes = arr_total * sizeof(unsigned int);

  unsigned int *array = malloc(bytes);
  unsigned int *result = malloc(bytes);
  if (array == NULL || result == NULL) {
    fprintf(stderr, "Could not allocate sort buffers\n");
    free(array);
    free(result);
    return 1;
  }

  srand(1);
  for (size_t i = 0; i < arr_total; ++i) {
    unsigned int high_bits = (unsigned int)rand() << 1;
    array[i] = high_bits | ((unsigned int)rand() & 1u);
  }

  printf("%zu elements (%zu subarrays of %zu), %zu workers\n",
         arr_total, n, k, t);
  puts("Before sorting:");
  print_array(array, arr_total);
  unsigned int original_checksum = calculate_checksum(array, arr_total);
  printf("Original checksum: %u\n", original_checksum);

  double elapsed = timed_sort(array, result, n, k, t);
  if (elapsed < 0.0) {
    free(result);
    free(array);
    return 1;
  }
  printf("Time: %.9f s\n", elapsed);

  puts("After merging:");
  print_array(result, arr_total);
  unsigned int final_checksum = calculate_checksum(result, arr_total);
  printf("Final checksum: %u\n", final_checksum);

  if (original_checksum != final_checksum) {
    fprintf(stderr, "Checksum mismatch!\n");
  }

  int sorted = is_sorted(result, arr_total);
  if (sorted) {
    puts("Array is correctly sorted!");
  } else {
    fprintf(stderr, "Sorting failed!\n");
  }

  free(result);
  free(array);
  return sorted && original_checksum == final_checksum ? 0 : 1;
}
