CC ?= cc
CFLAGS ?= -std=c17 -g -Wall -Wextra -Wpedantic
PYTHON ?= python3

SOURCE_DIR := task_1/src
PROGRAMS := build/tsort build/threads

.PHONY: all benchmark clean
all: $(PROGRAMS)

build/tsort: $(SOURCE_DIR)/tsort.c $(SOURCE_DIR)/parallel_sort.c $(SOURCE_DIR)/parallel_sort.h | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread $(LDFLAGS) -o $@ $(filter %.c,$^) $(LDLIBS)

build/threads: $(SOURCE_DIR)/threads.c | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread $(LDFLAGS) -o $@ $< $(LDLIBS)

build:
	mkdir -p $@

benchmark: build/tsort
	$(PYTHON) task_1/benchmark.py

clean:
	$(RM) $(PROGRAMS)
