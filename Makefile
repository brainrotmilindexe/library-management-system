# Library Management System — build helpers
#
#   make wasm    compile the C core to WebAssembly (needs emcc)
#   make test    build and run the C test suite natively
#   make serve   serve the site on http://localhost:3000
#   make seed    create the empty data/*.dat files

CC      ?= gcc
CFLAGS  ?= -std=c11 -Wall -Wextra -Wno-unused-parameter -Iinclude
SRC     := $(wildcard src/*.c)

.PHONY: all wasm test test-audit serve seed clean

all: wasm

wasm:
	./build-wasm.sh

test: build/test_native
	./build/test_native

test-audit: build/test_audit
	./build/test_audit

build/test_audit: $(SRC) tests/test_audit.c
	@mkdir -p build
	$(CC) $(CFLAGS) -DLIB_DATA_DIR='"audit-data"' $(SRC) tests/test_audit.c -o $@

build/test_native: $(SRC) tests/test_native.c
	@mkdir -p build
	$(CC) $(CFLAGS) -DLIB_DATA_DIR='"test-data"' $(SRC) tests/test_native.c -o $@

seed: build/seed_data
	@mkdir -p data
	./build/seed_data

build/seed_data: src/file_operations.c src/validation.c src/date_utils.c src/json.c tests/seed_data.c
	@mkdir -p build
	$(CC) $(CFLAGS) -DLIB_DATA_DIR='"data"' src/file_operations.c src/validation.c src/date_utils.c src/json.c tests/seed_data.c -o $@

serve:
	python3 -m http.server 3000 --bind 0.0.0.0

clean:
	rm -rf build test-data
