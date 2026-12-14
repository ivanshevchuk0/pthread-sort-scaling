#define _POSIX_C_SOURCE 200809L // clock_gettime()

#include "parallel_sort.h"

#include <ctype.h>  // isdigit
#include <errno.h>  // defines the integer variable errno, which is
//    set by system calls and some library functions in the event of an error
//    to indicate what went wrong
#include <limits.h> // INT_MAX, UINT_MAX
#include <stddef.h> // size_t
#include <stdint.h> // SIZE_MAX
#include <stdio.h>  // printf, etc
#include <stdlib.h> // exit, strtoull, random
#include <time.h>

static size_t positive_parse(const char *str) {
  if (*str == '\0') {
    fprintf(stderr, "Invalid number\n");
    exit(1);
  }

  // arrays in c are stored in contiguous memory, therefore, the elements are
  // stored directly next to each other
  for (const char *p = str; *p != '\0'; p++) {
    if (!isdigit((unsigned char)*p)) {
      fprintf(stderr, "Invalid number: %s\n",
              str); // receives the address stored in str and reads consecutive
                    // characters until it reaches \0
      exit(1);
    }
  }

  // convert string to the integer
  errno = 0; // reset
  unsigned long long value = strtoull(str, NULL, 10);
  if (errno == ERANGE || value > SIZE_MAX ||
      value == 0) { // ERANGE - result too large
    fprintf(stderr, "Invalid number: %s\n",
            str); // stream: stdin - 0, stdout - 1, stderr - 2
    exit(1);
  }
  return (size_t)value;
}

static void print_array(const unsigned int *array, size_t arr_total) {
  for (size_t i = 0; i < arr_total; ++i) {
    if (i == 10 && arr_total > 20) {
      i = arr_total - 10;
    }
    printf("%u\n", array[i]);
  }
}

static unsigned int calculate_checksum(const unsigned int *array,
                                       size_t arr_total) {
  //  XOR
  // 0 0 0
  // 0 1 1
  // 1 0 1
  // 1 1 0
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
  // Example from the project root: ./build/tsort 5 100 2
  // The arguments are positive integers representing:
  // • <n> — the number of subarrays;
  // • <k> — the number of elements in each subarray;
  // • <t> — the number of worker threads

  size_t n = positive_parse(argv[1]);
  size_t k = positive_parse(argv[2]);
  size_t t = positive_parse(argv[3]);

  printf("%zu\n", n);
  printf("%zu\n", k);
  printf("%zu\n", t);

  /* Array */
  if (n > SIZE_MAX / k) { // n * k > SIZE_MAX
    fprintf(stderr, "Out of the range! ");
    return 1;
  }
  size_t arr_total = n * k;
  printf("Total number of elements in the array: %zu\n", arr_total);

  if (arr_total >
      SIZE_MAX /
          sizeof(
              unsigned int)) { // arr_total  * sizeof(unsigned int) > SIZE_MAX
    fprintf(stderr, "Out of the range! ");
    return 1;
  }
  size_t bytes = arr_total * sizeof(unsigned int);

  // The malloc() function allocates size bytes and returns a pointer to the
  //   allocated memory

  unsigned int *array =
      malloc(bytes); // declares a pointer to dynamically allocated memory
  // unsigned int(4 byte) -> so for each element would be allocated 4 bytes

  // check whether malloc worked
  if (array == NULL) {
    fprintf(stderr, "Memory was not allocated!");
    free(array);
    return 1;
  }

  srand(1); // set a seed
  /* fill an array with some random numbers in unspecified range */
  for (size_t i = 0; i < arr_total; ++i) {
    array[i] =
        ((unsigned int)rand() << 1) |
        (rand() &
         1); // after those manipulations it becomes exactly equal to UINT_MAX
  }

  printf("RAND_MAX: %i\n", RAND_MAX); // 2147483647
  printf("INT_MAX:  %d\n", INT_MAX);  // 2147483647
  printf("UINT_MAX: %u\n", UINT_MAX); // 4294967295

  print_array(array, arr_total);
  printf("---------------------\n");
  unsigned int original_checksum = calculate_checksum(array, arr_total);
  printf("Original checksum: %u\n", original_checksum);

  // for (size_t i = 0; i < n; ++i) {
  //   bubble_sort(array + i * k,
  //               k); // moving and sorting the next subarray each time
  // }

  unsigned int *result = malloc(bytes);

  if (result == NULL) {
    fprintf(stderr, "Memory allocation failed!\n");
    free(array);
    return 1;
  }

  // time
  // struct timespec start, end; // timestamp

  // if (clock_gettime(CLOCK_MONOTONIC, &start) != 0) { // record the starting
  // time
  //   perror("clock_gettime");
  //   free(result);
  //   free(array);
  //   return 1;
  // }

  // if (parallel_sort(array, result, n, k, t) != 0) {
  //   free(result);
  //   free(array);
  //   return 1;
  // }

  // if (clock_gettime(CLOCK_MONOTONIC, &end) != 0) { // record the ending time
  //   perror("clock_gettime");
  //   free(result);
  //   free(array);
  //   return 1;
  // }

  // double elapsed = (end.tv_sec - start.tv_sec) +
  //                  (end.tv_nsec - start.tv_nsec) /
  //                      1e9; // dividing by it converts nanoseconds into
  //                      seconds

  // printf("Time: %.9f s\n", elapsed);

  double elapsed = timed_sort(array, result, n, k, t);

  if (elapsed < 0.0) {
    free(result);
    free(array);
    return 1;
  }

  printf("Time: %.9f s\n", elapsed);

  printf("After merging:\n");
  print_array(result, arr_total);

  unsigned int final_checksum = calculate_checksum(result, arr_total);

  printf("Original checksum: %u\n", original_checksum);
  printf("Final checksum: %u\n", final_checksum);

  if (original_checksum != final_checksum) {
    fprintf(stderr, "Checksum mismatch!\n");
  }

  if (is_sorted(result, arr_total)) {
    printf("Array is correctly sorted!\n");
  } else {
    fprintf(stderr, "Sorting failed!\n");
  }

  int valid =
      is_sorted(result, arr_total) && original_checksum == final_checksum;

  free(result);
  free(array);

  return valid ? 0 : 1;
}
