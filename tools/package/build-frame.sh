#!/usr/bin/env bash
# The Steam Frame's own build (task S.3): the game as a native Linux ARM64 program for
# SteamOS, packaged for the SteamOS Devkit Client (Runtime: Steam Linux Runtime 3.0
# ARM64 (Sniper)).
#
# Run it inside Valve's sniper SDK for arm64, so the program needs no newer C library
# than the Frame's runtime has (glibc 2.31). CI does this on an ARM64 machine:
#
#   docker run --rm -v "$PWD:/src" -w /src -e VIB_SHADER_INC_DIR=/src/build/frame-shaders \
#     registry.gitlab.steamos.cloud/steamrt/sniper/sdk/arm64:latest bash tools/package/build-frame.sh
#
# The SDK has no glslc, so the two shaders are compiled first, outside it:
#
#   glslc -mfmt=c -o build/frame-shaders/line.vert.inc apps/common/shaders/line.vert
#   glslc -mfmt=c -o build/frame-shaders/line.frag.inc apps/common/shaders/line.frag
#
# Output: dist/Ultimate-Vib-Ribbon-SteamFrame/ (the program, FRAME.txt, the licence and
# notices) and dist/Ultimate-Vib-Ribbon-SteamFrame-<version>.tar.gz.
set -euo pipefail

src="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$src"
max_glibc="${VIB_MAX_GLIBC:-2.31}"  # (the sniper runtime's)
arch="$(uname -m)"

# CMake 3.24 or newer (the project's minimum): Kitware's own build if the SDK's is older.
cmake_ok() {
  local v
  v="$(cmake --version 2>/dev/null | head -n1 | awk '{print $3}')" || return 1
  [ -n "$v" ] && [ "$(printf '%s\n3.24\n' "$v" | sort -V | head -n1)" = "3.24" ]
}
if ! cmake_ok; then
  ver=3.31.6
  echo "Fetching CMake $ver ($arch)"
  mkdir -p build/tools
  curl -fsSL "https://github.com/Kitware/CMake/releases/download/v$ver/cmake-$ver-linux-$arch.tar.gz" | tar xz -C build/tools
  export PATH="$src/build/tools/cmake-$ver-linux-$arch/bin:$PATH"
fi
command -v ninja >/dev/null || { echo "Needs ninja (ninja-build)"; exit 1; }
git config --global --add safe.directory "$src" 2>/dev/null || true  # (the commit in the version line)

# The SDK's default compiler is Debian 11's GCC 10, too old for this C++20; it has newer ones.
if [ -z "${CXX:-}" ]; then
  for v in 14 13 12; do
    if command -v "g++-$v" >/dev/null; then export CC="gcc-$v" CXX="g++-$v"; break; fi
  done
fi
echo "Compiler: ${CXX:-c++} ($("${CXX:-c++}" --version | head -n1))"

extra=()
if [ -n "${VIB_SHADER_INC_DIR:-}" ]; then extra+=("-DVIB_SHADER_INC_DIR=$VIB_SHADER_INC_DIR"); fi
cmake --preset frame -DVIB_WARNINGS_AS_ERRORS=ON "${extra[@]}"
cmake --build --preset frame

exe=build/frame/apps/game/vib-ribbon-vr
echo "== Checks"
readelf -h "$exe" | grep -E 'Class|Machine'
if [ "$arch" = aarch64 ]; then readelf -h "$exe" | grep -q AArch64 || { echo "not an ARM64 program"; exit 1; }; fi
# Only the runtime's own libraries: the C and C++ libraries and Vulkan's loader. (SDL and
# the OpenXR loader are linked in; SteamVR's OpenXR runtime is found by the loader.)
needed="$(readelf -d "$exe" | awk '/NEEDED/ {gsub(/[\[\]]/, "", $5); print $5}')"
echo "Needs: $(echo $needed)"
for lib in $needed; do
  case "$lib" in
    libc.so.6 | libm.so.6 | libstdc++.so.6 | libgcc_s.so.1 | libvulkan.so.1 | ld-linux-*.so.* | libdl.so.2 | libpthread.so.0 | librt.so.1) ;;
    *) echo "needs $lib, which the Frame's runtime may not have"; exit 1 ;;
  esac
done
newest="$(objdump -T "$exe" | grep -o 'GLIBC_[0-9.]*' | sed 's/GLIBC_//' | sort -V | tail -n1)"
echo "Newest C library function: glibc $newest (the runtime has $max_glibc)"
if [ "$(printf '%s\n%s\n' "$newest" "$max_glibc" | sort -V | tail -n1)" != "$max_glibc" ]; then
  echo "built against a newer C library than the Frame's runtime: build inside the sniper SDK"
  exit 1
fi

version="$(sed -n 's/^project(VibRibbonVR VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)"
out=dist/Ultimate-Vib-Ribbon-SteamFrame
rm -rf "$out"
mkdir -p "$out"
cp "$exe" "$out/"
strip "$out/vib-ribbon-vr" 2>/dev/null || true
cp docs/package/FRAME.txt docs/notices/THIRD_PARTY_NOTICES.txt LICENSE "$out/"
tar -C dist -czf "dist/Ultimate-Vib-Ribbon-SteamFrame-$version.tar.gz" Ultimate-Vib-Ribbon-SteamFrame
ls -l "$out" "dist/Ultimate-Vib-Ribbon-SteamFrame-$version.tar.gz"
