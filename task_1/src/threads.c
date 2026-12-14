#include <pthread.h>
#include <stdio.h>
#include <string.h> // strerror
#include <unistd.h> // sleep

void *
wait_th(void *arg) { // void* a pointer that can hold an object of any type
  (void)arg;
  sleep(2);
  printf("Thread ended!\n");
  return NULL; // terminates a thread
}
int main() {
  pthread_t thread;
  int status = pthread_create(&thread, NULL, wait_th, NULL);
  if (status != 0) {
    // strerror returns a pointer to a string that describes the error code
    // passed in the argument errnum;
    fprintf(stderr, "Error occurred: %s\n", strerror(status));
    return 1;
  }

  status = pthread_join(thread, NULL);
  if (status != 0) {
    fprintf(stderr, "Error occurred: %s\n", strerror(status));
    return 1;
  }

  printf("Done!\n");
  return 0;
}
