CC ?= cc
CFLAGS ?= -std=c17 -g -Wall -Wextra -Wpedantic
PYTHON ?= python3
BUILD_DIR ?= build

SOURCE_DIR := task_1/src
TEST_DIR := task_1/tests
BENCH_DIR := task_1/benchmarks
TSORT_SOURCES := $(SOURCE_DIR)/tsort.c $(SOURCE_DIR)/parallel_sort.c
TSORT_HEADER := $(SOURCE_DIR)/parallel_sort.h
BENCH_FLAGS := -std=c17 -O2 -Wall -Wextra -Wpedantic -pthread
PROGRAMS := $(BUILD_DIR)/tsort $(BUILD_DIR)/threads

.PHONY: all test benchmark clean
all: $(PROGRAMS)

$(BUILD_DIR)/tsort: $(TSORT_SOURCES) $(TSORT_HEADER) Makefile | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread $(LDFLAGS) -o $@ $(filter %.c,$^) $(LDLIBS)

$(BUILD_DIR)/threads: $(SOURCE_DIR)/threads.c Makefile | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread $(LDFLAGS) -o $@ $< $(LDLIBS)

$(BUILD_DIR)/test_sort: $(TEST_DIR)/test_sort.c $(SOURCE_DIR)/parallel_sort.c $(TSORT_HEADER) Makefile | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) -I$(SOURCE_DIR) $(CFLAGS) -pthread $(LDFLAGS) -o $@ $(filter %.c,$^) $(LDLIBS)

$(BUILD_DIR)/tsort-bench: $(TSORT_SOURCES) $(TSORT_HEADER) Makefile | $(BUILD_DIR)
	$(CC) $(BENCH_FLAGS) -o $@ $(filter %.c,$^)

$(BUILD_DIR):
	mkdir -p $@

test: $(BUILD_DIR)/test_sort $(BUILD_DIR)/tsort
	$(abspath $(BUILD_DIR)/test_sort)
	$(PYTHON) $(TEST_DIR)/test_cli.py $(BUILD_DIR)/tsort

benchmark: $(BUILD_DIR)/tsort-bench
	$(PYTHON) $(BENCH_DIR)/benchmark.py --binary $(BUILD_DIR)/tsort-bench \
		--output $(BUILD_DIR)/benchmark --compiler "$(CC)" --cflags "$(BENCH_FLAGS)"

clean:
	$(RM) $(PROGRAMS) $(BUILD_DIR)/test_sort $(BUILD_DIR)/tsort-bench
