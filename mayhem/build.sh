#!/usr/bin/env bash
#
# mayhem/build.sh — build sentry-native's fuzz targets and its unit-test suite.
#
# Runs inside the commit image as `mayhem` in /mayhem; re-runnable and offline (every dependency
# is vendored in-tree: vendor/jsmn.h, vendor/mpack.c, vendor/stb_sprintf.c). Configuration used
# everywhere: SENTRY_BACKEND=none (no crashpad/breakpad submodules), SENTRY_TRANSPORT=none (no
# libcurl), static library.
#
#   build-fuzz/   libsentry.a with $SANITIZER_FLAGS $DEBUG_FLAGS -> libFuzzer harnesses in
#                 mayhem/harnesses/ (+ *-standalone reproducers), all at /mayhem/<name>;
#                 harnesses may include src/ internals (fuzz_ratelimit: sentry_ratelimiter.h)
#   build-afl/    upstream's own AFL file-input harness tests/unit/fuzz.c (sentry_fuzz_json),
#                 compiled with afl-clang-fast + $SANITIZER_FLAGS -> /mayhem/sentry_fuzz_json
#   build-tests/  upstream's unit tests (sentry_test_unit) with normal flags, run by test.sh
# All three build dirs match upstream's .gitignore `/*build*`.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${STANDALONE_FUZZ_MAIN:=/opt/mayhem/StandaloneFuzzTargetMain.c}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"

COMMON=(-G Ninja -DSENTRY_BACKEND=none -DSENTRY_TRANSPORT=none -DSENTRY_BUILD_SHARED_LIBS=OFF
        -DSENTRY_BUILD_EXAMPLES=OFF)
# SanCov on the library AND the harness objects (LIB_FUZZING_ENGINE is only on the link line), so
# libFuzzer gets edge feedback from the parsers themselves.
LF_CFLAGS="-O1 -fsanitize=fuzzer-no-link $SANITIZER_FLAGS $DEBUG_FLAGS"
FUZZ_CFLAGS="-O1 $SANITIZER_FLAGS $DEBUG_FLAGS"

# 1) sanitized static library
cmake -S . -B build-fuzz "${COMMON[@]}" -DSENTRY_BUILD_TESTS=OFF -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_C_FLAGS_RELWITHDEBINFO=-O1 -DCMAKE_CXX_FLAGS_RELWITHDEBINFO=-O1 \
      -DCMAKE_C_FLAGS="$LF_CFLAGS" -DCMAKE_CXX_FLAGS="$LF_CFLAGS"
cmake --build build-fuzz -j"$MAYHEM_JOBS" --target sentry unwind

LIBS=("$SRC/build-fuzz/libsentry.a" "$SRC/build-fuzz/vendor/libunwind/libunwind.a" -lpthread -ldl -lrt -lm)
$CC $FUZZ_CFLAGS -c "$SRC/mayhem/lsan_off.c" -o "$SRC/build-fuzz/lsan_off.o"
$CC $FUZZ_CFLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$SRC/build-fuzz/standalone_main.o"

# 2) libFuzzer harnesses + standalone reproducers
for h in fuzz_envelope fuzz_msgpack fuzz_tracing fuzz_dsn fuzz_ratelimit; do
    $CC $LF_CFLAGS -DSENTRY_BUILD_STATIC -I"$SRC/include" -I"$SRC/src" -c "$SRC/mayhem/harnesses/$h.c" \
        -o "$SRC/build-fuzz/$h.o"
    $CC $FUZZ_CFLAGS $LIB_FUZZING_ENGINE "$SRC/build-fuzz/$h.o" "$SRC/build-fuzz/lsan_off.o" \
        "${LIBS[@]}" -o "/mayhem/$h"
    $CC $FUZZ_CFLAGS "$SRC/build-fuzz/standalone_main.o" "$SRC/build-fuzz/$h.o" \
        "$SRC/build-fuzz/lsan_off.o" "${LIBS[@]}" -o "/mayhem/$h-standalone"
done

# 3) upstream's AFL harness (tests/unit/fuzz.c), kept on AFL as upstream intends
afl-clang-fast $FUZZ_CFLAGS -c "$SRC/mayhem/lsan_off.c" -o "$SRC/build-fuzz/lsan_off_afl.o"
CC=afl-clang-fast CXX=afl-clang-fast++ \
cmake -S . -B build-afl "${COMMON[@]}" -DSENTRY_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_C_FLAGS_RELWITHDEBINFO=-O1 -DCMAKE_CXX_FLAGS_RELWITHDEBINFO=-O1 \
      -DCMAKE_C_FLAGS="$FUZZ_CFLAGS" -DCMAKE_CXX_FLAGS="$FUZZ_CFLAGS" \
      -DCMAKE_EXE_LINKER_FLAGS="$SRC/build-fuzz/lsan_off_afl.o"
cmake --build build-afl -j"$MAYHEM_JOBS" --target sentry_fuzz_json
cp -f build-afl/tests/unit/sentry_fuzz_json /mayhem/sentry_fuzz_json

# 4) unit tests with the project's normal flags
cmake -S . -B build-tests "${COMMON[@]}" -DSENTRY_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=RelWithDebInfo \
      -DCMAKE_C_FLAGS="$COVERAGE_FLAGS" -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS"
cmake --build build-tests -j"$MAYHEM_JOBS" --target sentry_test_unit
