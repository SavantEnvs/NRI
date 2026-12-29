#!/usr/bin/env bash
# Builds the NRI video-bitstream fuzz harnesses (sanitized + standalone reproducers) and the
# known-answer test (normal flags). The code under test is header-only (Source/Shared/SharedVideo.h,
# namespace nri::video), so it is compiled, instrumented, into each harness; no network, no CMake
# dependency fetches, nothing outside /mayhem is needed, and re-running is idempotent.
set -euo pipefail

[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"

INC="-IInclude -ISource/Shared -ISource -Imayhem"
TARGETS="fuzz_h264_annexb fuzz_h265_annexb fuzz_av1_obu_headers fuzz_av1_frame_header"

# Leak detection off at build time (SPEC §6.2 item 15); ASan + UBSan stay on.
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o /tmp/lsan_off.o
# Run-once driver is C: compile it as C so its LLVMFuzzerTestOneInput reference keeps C linkage.
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o /tmp/standalone_main.o

for t in $TARGETS; do
  $CXX -std=c++17 $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE $INC \
      "mayhem/$t.cpp" /tmp/lsan_off.o -o "/mayhem/$t"
  $CXX -std=c++17 $SANITIZER_FLAGS $DEBUG_FLAGS $INC \
      "mayhem/$t.cpp" /tmp/standalone_main.o /tmp/lsan_off.o -o "/mayhem/$t-standalone"
done

# Test oracle: known-answer test with the project's NORMAL flags (no sanitizers).
$CXX -std=c++17 -O1 $COVERAGE_FLAGS $INC mayhem/known_answer_test.cpp -o /mayhem/nri_video_kat
