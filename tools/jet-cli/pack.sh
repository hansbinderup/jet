#!/usr/bin/env bash
# Tests jet-cli for one system, packs it as dist/release/jet-cli-<name>.tar.gz (.zip on Windows),
# unpacks that and runs it: tools/jet-cli/pack.sh <name> <Rust target>
#
# The CLI workflow (.github/workflows/cli.yml) runs this on each system.
set -euo pipefail
cd "$(dirname "$0")/../.."

name=${1:?usage: tools/jet-cli/pack.sh <name> <Rust target>}
export CARGO_BUILD_TARGET=${2:?usage: tools/jet-cli/pack.sh <name> <Rust target>}
manifest=tools/jet-cli/Cargo.toml
bin=tools/jet-cli/target/$CARGO_BUILD_TARGET/release/jet-cli

rustup target add --toolchain stable "$CARGO_BUILD_TARGET"
cargo +stable test --release --locked --manifest-path "$manifest"
cargo +stable build --release --locked --config profile.release.strip=true --manifest-path "$manifest"

packed=$PWD/dist/jet-cli/$name unpacked=$PWD/build/jet-cli/$name release=$PWD/dist/release
rm -rf "$packed" "$unpacked"
mkdir -p "$packed" "$unpacked" "$release"
cp LICENSE "$packed"
if [[ $name == windows-* ]]; then
  cp "$bin.exe" "$packed"
  (cd "$packed" && 7z a "$release/jet-cli-$name.zip" jet-cli.exe LICENSE)
  (cd "$unpacked" && 7z x "$release/jet-cli-$name.zip")
else
  cp "$bin" "$packed"
  tar czf "$release/jet-cli-$name.tar.gz" -C "$packed" jet-cli LICENSE
  tar xzf "$release/jet-cli-$name.tar.gz" -C "$unpacked"
fi

jet=$unpacked/jet-cli
test "$("$jet" --version | tr -d '\r')" = "jet-cli $(tr -d '\r' < version.txt)"
cd examples
"$jet" validate
"$jet" test
"$jet" build
