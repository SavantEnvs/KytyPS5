# syntax=docker/dockerfile:1.7
# Commit image for KytyPS5 (C++20 PS5 emulator). Builds on the org base; adds the apt packages the
# upstream CMake build needs and pre-fetches everything upstream's 3rdparty/CMakeLists.txt downloads at
# configure time (FetchContent + the Noto Sans fonts) into /opt/toolchains/deps, so mayhem/build.sh
# configures and builds fully offline.
FROM ghcr.io/savantenvs/base:20261023

ARG COMMIT
ARG REPO_URL
ARG SOURCE_DATE_EPOCH
ARG SANITIZER_FLAGS
ARG COVERAGE_FLAGS=
ARG MAYHEM_JOBS=

USER root
RUN [ -n "$SOURCE_DATE_EPOCH" ] && repro-sources-list.sh || true ; \
    apt-get update && apt-get install -yq --no-install-recommends \
      glslang-tools nasm pkg-config ca-certificates git curl \
      libx11-dev libxext-dev libxcursor-dev libxi-dev libxrandr-dev libxfixes-dev libxss-dev libxtst-dev \
      libxkbcommon-dev libwayland-dev wayland-protocols libudev-dev libdbus-1-dev libasound2-dev \
      libpulse-dev libgl1-mesa-dev libegl-dev \
 && rm -rf /var/lib/apt/lists/*

# FetchContent sources, pinned to the exact commits upstream's 3rdparty/CMakeLists.txt pins.
# build.sh passes FETCHCONTENT_SOURCE_DIR_<NAME>=<dir>/src + FETCHCONTENT_FULLY_DISCONNECTED=ON.
# 3rdparty/ffmpeg-core downloads a prebuilt static FFmpeg package (release tag = the submodule's
# short SHA) at configure time; it is unpacked here and passed as FFMPEG_PREBUILT_DIR (the
# submodule's own override). It ships only headers + static libs, so it has no src/.
RUN set -eux; D=/opt/toolchains/deps; \
    fetch() { name=$1 url=$2 rev=$3; d=$D/$name-$rev/src; mkdir -p "$d"; \
      git -C "$d" init -q; git -C "$d" remote add origin "$url"; \
      git -C "$d" fetch -q --depth 1 origin "$rev"; git -C "$d" checkout -q FETCH_HEAD; \
      if [ "${4:-}" = rec ]; then git -C "$d" submodule update -q --init --recursive --depth 1; fi; \
      rm -rf "$d/.git"; }; \
    fetch opus     https://github.com/xiph/opus.git            ddbe48383984d56acd9e1ab6a090c54ca6b735a6; \
    fetch openxr   https://github.com/KhronosGroup/OpenXR-SDK.git f2448a8797c85814aa892efc1ab8707900fbcc78; \
    fetch xbyak    https://github.com/herumi/xbyak.git          44a72f369268f7d552650891b296693e91db86bb; \
    fetch zydis    https://github.com/zyantific/zydis.git       120e0e705f8e3b507dc49377ac2879979f0d545c rec; \
    fetch zstd     https://github.com/facebook/zstd.git         f8745da6ff1ad1e7bab384bd1f9d742439278e99; \
    fetch zarchive https://github.com/Exzap/ZArchive.git        d2c717730092c7bf8cbb033b12fd4001b7c4d932; \
    n=$D/noto-sans-42af67cc/src; mkdir -p "$n"; \
    base=https://raw.githubusercontent.com/notofonts/notofonts.github.io/42af67ccd12bc0e31ed85384bf73e39248265374/fonts; \
    for f in LICENSE:f2095b08bed08b23a6fe26112fcd679a2bee3f002eef077eb05d215ed1051bd8 \
             NotoSans/hinted/ttf/NotoSans-Regular.ttf:478c558ea716033cd60c03438f628dfa75694dcf6b5f6d505a2f05fd2b4f3823 \
             NotoSans/hinted/ttf/NotoSans-Bold.ttf:1df075a380fc7cb898acf64c1f7b3b4dd780de3caa860178bf929de35817a913 \
             NotoSans/hinted/ttf/NotoSans-Italic.ttf:467e3f89eeca4108bb8710a2b9e0cf2281ac56d5b0609211a83776d0505eecb5 \
             NotoSans/hinted/ttf/NotoSans-BoldItalic.ttf:1b602a9d6353be42c91df097a4857b69fa2696f26703d7a33b54a15d87c2622c; do \
      p=${f%%:*}; h=${f##*:}; curl -fsSL -o "$n/$(basename $p)" "$base/$p"; \
      echo "$h  $n/$(basename $p)" | sha256sum -c -; done; \
    f=$D/ffmpeg-core-9ac4cfd195f1; mkdir -p "$f"; \
    curl -fsSL -o /tmp/ffmpeg.zip https://github.com/KytyPS5/ext-ffmpeg-core/releases/download/9ac4cfd195f1/ffmpeg-linux-x64.zip; \
    echo "f4659ad09e6f2b99ecf0227ca56fe4bbb34572cdd8d85ff85384f74ba38f23ef  /tmp/ffmpeg.zip" | sha256sum -c -; \
    (cd "$f" && cmake -E tar xf /tmp/ffmpeg.zip); rm /tmp/ffmpeg.zip; test -f "$f/include/libavcodec/avcodec.h"; \
    chmod -R a+rX $D

# ZArchive is patched by upstream's FetchContent PATCH_COMMAND, which does not run for a
# FETCHCONTENT_SOURCE_DIR override, so apply the same in-tree patch to the cached copy here.
COPY --chown=0:0 3rdparty/patches/zarchive-reader.patch /tmp/zarchive-reader.patch
RUN cd /opt/toolchains/deps/zarchive-d2c717730092c7bf8cbb033b12fd4001b7c4d932/src \
 && git apply --ignore-whitespace /tmp/zarchive-reader.patch && rm /tmp/zarchive-reader.patch \
 && chmod -R a+rX .

USER mayhem
WORKDIR /mayhem
COPY --chown=2000:2000 . /mayhem

RUN if [ -x /opt/mayhem/ccache/prefill ]; then /opt/mayhem/ccache/prefill bash mayhem/build.sh; \
    else bash mayhem/build.sh; fi
RUN if [ -f mayhem/test.sh ]; then bash mayhem/test.sh; else echo "no mayhem/test.sh"; fi

LABEL org.opencontainers.image.source="${REPO_URL}" \
      org.opencontainers.image.revision="${COMMIT}" \
      rlenv.tier="commit" \
      rlenv.source_date_epoch="${SOURCE_DATE_EPOCH}" \
      rlenv.user="mayhem"

USER mayhem
WORKDIR /mayhem
