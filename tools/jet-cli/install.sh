#!/bin/sh
# Installs jet-cli on Linux or macOS from a Jet release:
#
#   curl -fsSL https://hansbinderup.github.io/jet/install.sh | sh
#   curl -fsSL https://hansbinderup.github.io/jet/install.sh | sh -s 0.8.0
#
# The argument is the release to install [default: the latest].
#
# JET_CLI_DIR        where to put jet-cli [default: ~/.local/bin]
# JET_CLI_RELEASES   a copy of the GitHub releases to download from
set -eu

# In a function, so that a download cut off halfway runs nothing.
main() {
  releases=${JET_CLI_RELEASES:-https://github.com/hansbinderup/jet/releases}
  dir=${JET_CLI_DIR:-$HOME/.local/bin}
  version=${1:-latest}
  case $version in
    latest) url=$releases/latest/download ;;
    [0-9]* | v[0-9]*) url=$releases/download/v${version#v} ;;
    *) fail "expected a version such as 0.8.0, got '$version'" ;;
  esac

  case $(uname -s) in
    Linux) os=linux ;;
    Darwin) os=macos ;;
    *) fail "no download for $(uname -s); see $releases" ;;
  esac
  case $(uname -m) in
    x86_64 | amd64) arch=x64 ;;
    arm64 | aarch64) arch=arm64 ;;
    *) fail "no download for $(uname -m); build it with cargo install --git https://github.com/hansbinderup/jet jet-cli" ;;
  esac
  # An Intel shell on Apple silicon says x86_64.
  if [ "$os" = macos ] && [ "$(sysctl -n hw.optional.arm64 2>/dev/null || true)" = 1 ]; then
    arch=arm64
  fi

  file=jet-cli-$os-$arch.tar.gz
  tmp=$(mktemp -d)
  trap 'rm -rf "$tmp"' EXIT
  curl -fsSL "$url/$file" -o "$tmp/$file" || fail "cannot download $url/$file"
  curl -fsSL "$url/jet-cli-sha256.txt" -o "$tmp/sums" || fail "cannot download $url/jet-cli-sha256.txt"
  want=$(awk -v file="$file" '$2 == file { print $1 }' "$tmp/sums")
  got=$(sha256 "$tmp/$file")
  [ -n "$want" ] && [ "$got" = "$want" ] || fail "$file doesn't match its checksum, so nothing was installed"
  tar xzf "$tmp/$file" -C "$tmp" jet-cli
  mkdir -p "$dir"
  # Moved into place, so an update also works while the old one is running.
  cp "$tmp/jet-cli" "$dir/.jet-cli.new"
  mv -f "$dir/.jet-cli.new" "$dir/jet-cli"

  echo "Installed $("$dir/jet-cli" --version) to $dir/jet-cli"
  case ":$PATH:" in
    *":$dir:"*) ;;
    *) echo "$dir is not on your PATH. Add this to your shell's profile: export PATH=\"$dir:\$PATH\"" ;;
  esac
}

# macOS has shasum, Linux has sha256sum.
sha256() {
  if command -v sha256sum >/dev/null; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -d ' ' -f 1
}

fail() {
  echo "install.sh: $1" >&2
  exit 1
}

main "$@"
