CC = gcc
WARN = -std=c11 -Wall -Wextra

all: build/cachesim build/trace build/bench

build/cachesim: src/main.c src/cache.c src/cache.h
	mkdir -p build
	$(CC) $(WARN) -O2 -g -fsanitize=address,undefined src/main.c src/cache.c -o $@

build/trace: src/trace.c
	mkdir -p build
	$(CC) $(WARN) -O2 src/trace.c -o $@

# No sanitizers here: they would distort the timings.
build/bench: src/bench.c
	mkdir -p build
	$(CC) $(WARN) -O2 -g src/bench.c -o $@

# Hand-worked traces, reference matrix results, then random traces vs. Python.
test: all
	tests/run.sh
	python3 tests/random_test.py

# Regenerate the README charts (needs matplotlib).
plots: all
	python3 scripts/plot.py

clean:
	rm -rf build

.PHONY: all test plots clean
