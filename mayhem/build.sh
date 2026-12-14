#!/usr/bin/env bash
# mayhem/build.sh — KytyPS5: sanitized libFuzzer harnesses + upstream's own test programs.
# Configures upstream's CMake project twice, fully offline (FetchContent content and the Noto Sans
# fonts are pre-fetched by mayhem/Dockerfile under /opt/toolchains/deps):
#   mayhem/build/fuzz  ASan+UBSan+SanCov, DWARF 3; the harness targets are injected through
#                      CMAKE_PROJECT_Kyty_INCLUDE (mayhem/cmake/), upstream files are untouched.
#   mayhem/build/tests upstream's normal flags; builds the test programs mayhem/test.sh runs.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${STANDALONE_FUZZ_MAIN:=/opt/mayhem/StandaloneFuzzTargetMain.c}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export CC CXX
cd "$SRC"

DEPS=/opt/toolchains/deps
deps_args=(
  -DFETCHCONTENT_FULLY_DISCONNECTED=ON
  -DFETCHCONTENT_SOURCE_DIR_OPUS=$DEPS/opus-ddbe48383984d56acd9e1ab6a090c54ca6b735a6/src
  -DFETCHCONTENT_SOURCE_DIR_OPENXR=$DEPS/openxr-f2448a8797c85814aa892efc1ab8707900fbcc78/src
  -DFETCHCONTENT_SOURCE_DIR_XBYAK=$DEPS/xbyak-44a72f369268f7d552650891b296693e91db86bb/src
  -DFETCHCONTENT_SOURCE_DIR_ZYDIS=$DEPS/zydis-120e0e705f8e3b507dc49377ac2879979f0d545c/src
  -DFETCHCONTENT_SOURCE_DIR_ZSTD=$DEPS/zstd-f8745da6ff1ad1e7bab384bd1f9d742439278e99/src
  -DFETCHCONTENT_SOURCE_DIR_ZARCHIVE_SOURCE=$DEPS/zarchive-d2c717730092c7bf8cbb033b12fd4001b7c4d932/src
  # 3rdparty/ffmpeg-core's own override for its configure-time download (prebuilt static libs).
  -DFFMPEG_PREBUILT_DIR=$DEPS/ffmpeg-core-9ac4cfd195f1
  # Upstream's launcher needs Qt >= 6.8; it is not part of any target here.
  -DKYTY_BUILD_LAUNCHER=OFF
  # Compile caching is the grader's job (SPEC §6.2 item 17); keep upstream's auto-ccache off.
  -DCMAKE_C_COMPILER_LAUNCHER= -DCMAKE_CXX_COMPILER_LAUNCHER=
)

# Upstream's configure file(DOWNLOAD)s the Noto Sans fonts into ${FETCHCONTENT_BASE_DIR}/noto-sans
# with a pinned SHA256; a file already there with the right hash is not downloaded again.
seed_fonts() {
  mkdir -p "$1/_deps/noto-sans"
  cp -f "$DEPS"/noto-sans-42af67cc/src/* "$1/_deps/noto-sans/"
}

configure() { # <build dir> <build type> <c/cxx flags> <linker flags> [extra -D...]
  local dir=$1 type=$2 flags=$3 ldflags=$4; shift 4
  seed_fonts "$dir"
  cmake -S . -B "$dir" -G Ninja -DCMAKE_BUILD_TYPE="$type" \
    -DCMAKE_C_FLAGS="$flags" -DCMAKE_CXX_FLAGS="$flags" \
    -DCMAKE_EXE_LINKER_FLAGS="$ldflags" \
    "${deps_args[@]}" "$@"
}

# 1) Fuzz build: the whole project compiled with the sanitizers + SanCov, DWARF 3.
# Build type "Fuzz" has no CMAKE_<LANG>_FLAGS_FUZZ, so CMake adds nothing per-config: no -DNDEBUG,
# and the stb_image / stb_truetype asserts (STBI_ASSERT / STBTT_assert = assert) stay compiled in.
# The optimisation level is set here instead. Upstream still selects KYTY_BUILD_RELEASE (any type
# that is not "Debug"), as in its normal build.
FUZZ_FLAGS="$SANITIZER_FLAGS -fsanitize=fuzzer-no-link $DEBUG_FLAGS -O2"
configure mayhem/build/fuzz Fuzz "$FUZZ_FLAGS" "$SANITIZER_FLAGS" \
  -DCMAKE_PROJECT_Kyty_INCLUDE="$SRC/mayhem/cmake/project_include.cmake" \
  -DKYTY_FUZZ_ENGINE="$LIB_FUZZING_ENGINE" \
  -DKYTY_STANDALONE_MAIN="$STANDALONE_FUZZ_MAIN" \
  -DKYTY_LSAN_OFF="$SRC/mayhem/lsan_off.cc"  # __lsan_is_turned_off(), linked into every fuzz + standalone binary
cmake --build mayhem/build/fuzz -j"$MAYHEM_JOBS" --target kyty_mayhem_fuzzers
for t in fuzz_trophy_package fuzz_archive fuzz_jpeg_dec fuzz_png_dec fuzz_ngs2_waveform \
         fuzz_http_uri fuzz_ces fuzz_font fuzz_param_sfo fuzz_eh_frame \
         fuzz_psml fuzz_ajm_parse; do
  install -m 755 "mayhem/build/fuzz/$t" "/mayhem/$t"
  install -m 755 "mayhem/build/fuzz/$t-standalone" "/mayhem/$t-standalone"
done

# 2) Upstream's own tests, normal flags (the oracle mayhem/test.sh runs): the headless set upstream's
# Linux CI builds and runs (.github/workflows/build.yml, minus the Qt launcher), the tests of the
# libraries the fuzz targets reach, and the other headless tests. mayhem/test.sh lists the registered tests it leaves out.
TEST_TARGETS=(
  # upstream CI set
  page_manager_tests memory_tracker_tests audio_out2_port_tests ngs2_sampler_tests pad_haptics_tests
  controller_settings_tests host_input_tests ime_dialog_tests lru_cache_tests
  virtual_memory_allocation_tests resource_tracking_tests scalar_provenance_tests
  resource_materialization_tests shader_vertex_metadata_tests archive_file_tests avplayer_file_tests
  # the fuzzed libraries
  trophy_system_tests jpeg_dec_tests common_tests ces_tests http_uri_parse_tests psml_tests
  playgo_tests ajm_resample_tests
  # the other headless tests that pass in this image
  png_enc_tests jpeg_enc_tests rtc_tests save_data_memory_tests save_data_dialog_tests
  user_service_tests vr_tracker2_tests sync_on_address_tests event_queue_lifetime_tests
  bit_array_tests build_flags_tests  # (guest_red_zone_patcher reuses virtual_memory_allocation_tests)
  image_page_table_tests occlusion_queries_tests  # headless; upstream's Windows CI runs them
  audio_out_timing_tests  # fakes SDL audio and the clock; upstream's Windows CI runs it
  voice_tests  # libVoice argument validation (gtest), no device
)
configure mayhem/build/tests Release "$COVERAGE_FLAGS" "$COVERAGE_FLAGS"
cmake --build mayhem/build/tests -j"$MAYHEM_JOBS" --target "${TEST_TARGETS[@]}"
