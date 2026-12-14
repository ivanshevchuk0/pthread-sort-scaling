#include "parallel_sort.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int compare_unsigned(const void *left, const void *right) {
  unsigned int a = *(const unsigned int *)left;
  unsigned int b = *(const unsigned int *)right;
  return (a > b) - (a < b);
}

static void check_sort(const unsigned int *input, size_t n, size_t k, size_t t) {
  size_t count = n * k;
  size_t bytes = count * sizeof(*input);
  unsigned int *work = malloc(bytes);
  unsigned int *expected = malloc(bytes);
  unsigned int *result = malloc(bytes);
  if (work == NULL || expected == NULL || result == NULL) {
    fputs("Could not allocate test buffers\n", stderr);
    free(work);
    free(expected);
    free(result);
    exit(EXIT_FAILURE);
  }

  memcpy(work, input, bytes);
  memcpy(expected, input, bytes);
  qsort(expected, count, sizeof(*expected), compare_unsigned);

  int status = parallel_sort(work, result, n, k, t);
  for (size_t i = 0; status == 0 && i < count; ++i) {
    if (result[i] != expected[i]) {
      status = 1;
    }
  }

  free(work);
  free(expected);
  free(result);
  if (status != 0) {
    fprintf(stderr, "Reference comparison failed for n=%zu, k=%zu, t=%zu\n",
            n, k, t);
    exit(EXIT_FAILURE);
  }

}

int main(void) {
  const unsigned int single[] = {UINT_MAX};
  const unsigned int mixed[] = {UINT_MAX, 0, 7, 7, 2, 0, 5, 2, UINT_MAX, 1, 0, 7};
  const unsigned int equal[] = {9, 9, 9, 9, 9, 9};
  unsigned int sorted[256], reversed[256], patterned[256];
  for (size_t i = 0; i < 256; ++i) {
    sorted[i] = (unsigned int)i;
    reversed[i] = (unsigned int)(255 - i);
    patterned[i] = (unsigned int)((i * 13 + 19) % 31);
  }

  check_sort(single, 1, 1, 1);
  check_sort(mixed, 12, 1, 3);
  check_sort(mixed, 1, 12, 8);
  check_sort(mixed, 3, 4, 2);
  check_sort(equal, 2, 3, 4);
  check_sort(sorted, 8, 32, 1);
  check_sort(reversed, 8, 32, 4);
  for (size_t repeat = 0; repeat < 20; ++repeat) {
    check_sort(patterned, 17, 15, 6);
  }
  puts("27 exact comparisons with qsort passed");
  return 0;
}
