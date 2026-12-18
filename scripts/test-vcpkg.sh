#!/usr/bin/env bash
# Installs the vcpkg port from dist/ (run `npm run package` first) and builds
# packages/cpp/example against it with find_package(jet).
#
# The port downloads the release tarball from GitHub; this script puts the
# locally built tarball where vcpkg would cache that download, so it tests
# the version you just built, before it is released.
#
# Needs VCPKG_ROOT (GitHub's Ubuntu runners set VCPKG_INSTALLATION_ROOT).
set -euo pipefail
cd "$(dirname "$0")/.."

VCPKG_ROOT=${VCPKG_ROOT:-${VCPKG_INSTALLATION_ROOT:-}}
if [ -z "$VCPKG_ROOT" ]; then
  echo "error: set VCPKG_ROOT to a vcpkg checkout" >&2
  exit 1
fi
version=$(cat version.txt)
build=build/vcpkg

rm -rf "$build"
mkdir -p "$build/downloads"
cp "dist/release/jet-cpp-$version.tar.gz" "$build/downloads/"

"$VCPKG_ROOT/vcpkg" install jet-lang \
  --classic \
  --overlay-ports=dist/packages/vcpkg \
  --x-install-root="$build/installed" \
  --downloads-root="$build/downloads" \
  --x-buildtrees-root="$build/buildtrees" \
  --x-packages-root="$build/packages" \
  --binarysource=clear

cmake -S packages/cpp/example -B "$build/example" \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
  -DVCPKG_INSTALLED_DIR="$PWD/$build/installed"
cmake --build "$build/example"
ctest --test-dir "$build/example" --output-on-failure
