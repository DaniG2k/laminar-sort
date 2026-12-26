GO ?= go
RUBY ?= ruby
PYTHON ?= python3

# C++: clang++ unless CXX is given on the command line or in the environment. CC builds the C99
# smoke test of the C ABI.
ifeq ($(origin CXX),default)
CXX := clang++
endif
CPP_BUILD := cpp/build
CPP_FLAGS := -std=c++20 -Wall -Wextra -Wpedantic -Werror -Icpp/include -Icpp/support -Icpp/ffi
CPP_ASAN := -O1 -g1 -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer
C99_FLAGS := -std=c99 -Wall -Wextra -Wpedantic -Werror -Icpp/ffi
CPP_LIB := cpp/include/laminar_sort.hpp cpp/support/generators.hpp
CPP_FFI := cpp/ffi/laminar_ffi.cpp cpp/ffi/laminar_ffi.h
CPP_TEST := cpp/tests/test_laminar.cpp cpp/tests/odr_probe.hpp $(CPP_LIB) $(CPP_FFI)
# The second translation unit of the ODR test is built with every switch changed.
CPP_ODR_SWITCHES := -DLAMINAR_SCRATCH_DIV=4 -DLAMINAR_MERGE_CHAINS=1 -DLAMINAR_RUNS=0 -DLAMINAR_TOLERANT=0 \
	-DLAMINAR_GALLOP=0
BENCH_ARGS ?=

.PHONY: test test-ruby test-go test-cpp test-cpp-asan verify verify-cpp-networks bench-go bench-cpp

test: test-ruby test-go test-cpp verify

test-ruby:
	$(RUBY) ruby/test/laminar_sort_test.rb
	$(RUBY) ruby/bin/demo.rb

test-go:
	cd go && $(GO) vet ./... && $(GO) test -race -v -run '^Test' ./...

verify:
	$(PYTHON) verify/verify_networks.py
	$(PYTHON) verify/verify_spec.py docs/spec.md

# The sorting networks in the C++ header must be the verified generator's output, verbatim.
verify-cpp-networks:
	@mkdir -p $(CPP_BUILD)
	$(PYTHON) verify/verify_networks.py --emit-cpp > $(CPP_BUILD)/networks.generated
	sed -n '/^\/\/ >>> networks$$/,/^\/\/ <<< networks$$/p' cpp/include/laminar_sort.hpp | sed '1d;$$d' \
		| diff -B $(CPP_BUILD)/networks.generated -

test-cpp: verify-cpp-networks $(CPP_BUILD)/test_laminar $(CPP_BUILD)/test_ffi_c99 $(CPP_BUILD)/test_fast_math
	$(CPP_BUILD)/test_laminar
	$(CPP_BUILD)/test_ffi_c99
	$(CPP_BUILD)/test_fast_math

test-cpp-asan: $(CPP_BUILD)/test_laminar_asan
	$(CPP_BUILD)/test_laminar_asan

$(CPP_BUILD)/test_odr_tu.o: cpp/tests/test_odr_tu.cpp cpp/tests/odr_probe.hpp $(CPP_LIB)
	@mkdir -p $(CPP_BUILD)
	$(CXX) $(CPP_FLAGS) -O3 $(CPP_ODR_SWITCHES) -c $< -o $@

$(CPP_BUILD)/test_odr_tu_asan.o: cpp/tests/test_odr_tu.cpp cpp/tests/odr_probe.hpp $(CPP_LIB)
	@mkdir -p $(CPP_BUILD)
	$(CXX) $(CPP_FLAGS) $(CPP_ASAN) $(CPP_ODR_SWITCHES) -c $< -o $@

$(CPP_BUILD)/test_laminar: $(CPP_TEST) $(CPP_BUILD)/test_odr_tu.o
	$(CXX) $(CPP_FLAGS) -O3 cpp/tests/test_laminar.cpp cpp/ffi/laminar_ffi.cpp $(CPP_BUILD)/test_odr_tu.o -o $@

$(CPP_BUILD)/test_laminar_asan: $(CPP_TEST) $(CPP_BUILD)/test_odr_tu_asan.o
	$(CXX) $(CPP_FLAGS) $(CPP_ASAN) cpp/tests/test_laminar.cpp cpp/ffi/laminar_ffi.cpp \
		$(CPP_BUILD)/test_odr_tu_asan.o -o $@

# The C ABI from strict C99: laminar_ffi.h must be valid C, and its layout must match the C++ side.
$(CPP_BUILD)/laminar_ffi.o: $(CPP_FFI) cpp/include/laminar_sort.hpp
	@mkdir -p $(CPP_BUILD)
	$(CXX) $(CPP_FLAGS) -O3 -c cpp/ffi/laminar_ffi.cpp -o $@

$(CPP_BUILD)/test_ffi_c99.o: cpp/tests/test_ffi_c99.c cpp/ffi/laminar_ffi.h
	@mkdir -p $(CPP_BUILD)
	$(CC) $(C99_FLAGS) -c $< -o $@

$(CPP_BUILD)/test_ffi_c99: $(CPP_BUILD)/test_ffi_c99.o $(CPP_BUILD)/laminar_ffi.o
	$(CXX) $^ -o $@

# NaN placement when the compiler is told that NaNs do not exist.
$(CPP_BUILD)/test_fast_math: cpp/tests/test_fast_math.cpp cpp/include/laminar_sort.hpp
	@mkdir -p $(CPP_BUILD)
	$(CXX) $(CPP_FLAGS) -O3 -ffast-math $< -o $@

$(CPP_BUILD)/bench_laminar: cpp/bench/bench_laminar.cpp $(CPP_LIB)
	@mkdir -p $(CPP_BUILD)
	$(CXX) $(CPP_FLAGS) -O3 cpp/bench/bench_laminar.cpp -o $@

bench-go:
	cd go && $(GO) test -run '^$$' -bench=. -benchmem -count=3 ./...

# make bench-cpp BENCH_ARGS="--sizes 1000000 --types i64"   (see cpp/bench/bench_laminar.cpp)
bench-cpp: $(CPP_BUILD)/bench_laminar
	$(CPP_BUILD)/bench_laminar $(BENCH_ARGS)
