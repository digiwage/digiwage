#!/usr/bin/env bash
# Run on the native Linux runner against freshly built, trusted executables.
# Do not use ldd for cross-architecture or untrusted binaries.
set -euo pipefail
out=${1:?output directory required}
mkdir -p "$out"
fail=0
record() {
  local name=$1 rc=0
  shift
  "$@" > "$out/$name.txt" 2>&1 || rc=$?
  printf '%s\t%s\n' "$name" "$rc" >> "$out/runtime-results.tsv"
  if [ "$rc" -ne 0 ]; then
    cat "$out/$name.txt"
    fail=1
  fi
}
: > "$out/runtime-results.tsv"
# Observe the original runner environment before installing runtime libraries.
for pair in daemon:src/digiwaged cli:src/digiwage-cli qt:src/qt/digiwage-qt; do
  name=${pair%%:*}
  bin=${pair#*:}
  test -x "$bin"
  readelf -d "$bin" > "$out/$name-elf-dynamic.txt"
  ldd "$bin" > "$out/$name-linkage-before.txt" 2>&1 || true
done
# Install runtime packages only AFTER compilation, not development headers.
# The known missing library is libxcb-icccm4. The rest are candidate XCB
# runtime prerequisites; the post-install closure check is authoritative.
packages=(libxcb1 libxcb-icccm4 libxcb-image0 libxcb-keysyms1
          libxcb-render-util0 libxcb-util1 libxkbcommon0 libxkbcommon-x11-0
          libxcb-render0 libxcb-shm0 libxcb-xfixes0 libxcb-randr0
          libxcb-shape0 libxcb-sync1 libxcb-xkb1 libxcb-xinerama0
          libfontconfig1 libfreetype6 libdbus-1-3 libexpat1 libuuid1
          libpng16-16 zlib1g libbrotli1 libxau6 libxdmcp6 libbsd0 libmd0
          xvfb xauth xkb-data fonts-dejavu-core)
record apt-update sudo apt-get update
record apt-install sudo apt-get install -y --no-install-recommends "${packages[@]}"
record runtime-package-versions dpkg-query -W -f='${Package}\t${Version}\n' "${packages[@]}"
for pair in daemon:src/digiwaged cli:src/digiwage-cli qt:src/qt/digiwage-qt; do
  name=${pair%%:*}
  bin=${pair#*:}
  record "$name-linkage" ldd "$bin"
  if grep -Eq 'not found|version .*not found' "$out/$name-linkage.txt"; then
    cat "$out/$name-linkage.txt"
    fail=1
  fi
done
# Version-only execution in a fresh home and network namespace. Never run as root.
# XCB is the compiled-in platform; Xvfb supplies a real virtual X11 display.
sandbox=$(mktemp -d)
trap 'rm -rf -- "$sandbox"' EXIT
mkdir -m 700 "$sandbox/home" "$sandbox/config" "$sandbox/cache" "$sandbox/data" "$sandbox/runtime" "$sandbox/chain"
account=$(id -un)
test "$(id -u)" -ne 0
isolated=(sudo unshare --net -- runuser -u "$account" -- env -i
  PATH=/usr/bin:/bin HOME="$sandbox/home" XDG_CONFIG_HOME="$sandbox/config"
  XDG_CACHE_HOME="$sandbox/cache" XDG_DATA_HOME="$sandbox/data"
  XDG_RUNTIME_DIR="$sandbox/runtime" LC_ALL=C)
ulimit -c 0
record daemon-version timeout 60s "${isolated[@]}" src/digiwaged -datadir="$sandbox/chain" --version
record cli-version timeout 60s "${isolated[@]}" src/digiwage-cli -datadir="$sandbox/chain" --version
record qt-version timeout 60s "${isolated[@]}" QT_QPA_PLATFORM=xcb QT_DEBUG_PLUGINS=1 xvfb-run -a -s '-screen 0 1024x768x24 -nolisten tcp' src/qt/digiwage-qt -datadir="$sandbox/chain" --version
record qt-test-version timeout 60s "${isolated[@]}" QT_QPA_PLATFORM=xcb QT_DEBUG_PLUGINS=1 xvfb-run -a -s '-screen 0 1024x768x24 -nolisten tcp' src/qt/digiwage-qt -datadir="$sandbox/chain" -testnet --version
record qt-regtest-version timeout 60s "${isolated[@]}" QT_QPA_PLATFORM=xcb QT_DEBUG_PLUGINS=1 xvfb-run -a -s '-screen 0 1024x768x24 -nolisten tcp' src/qt/digiwage-qt -datadir="$sandbox/chain" -regtest --version
record qt-help timeout 60s "${isolated[@]}" QT_QPA_PLATFORM=xcb QT_DEBUG_PLUGINS=1 xvfb-run -a -s '-screen 0 1024x768x24 -nolisten tcp' src/qt/digiwage-qt -datadir="$sandbox/chain" -help
product_version=$(sed -n 's/^#define DIGIWAGE_RELEASE_VERSION "\([0-9][0-9.]*\)"$/\1/p' src/config/bitcoin-config.h)
[[ "$product_version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
if [[ ${GITHUB_REF:-} == refs/tags/v3.* ]]; then
  test "$GITHUB_REF" = "refs/tags/v$product_version"
fi
for name in daemon cli qt qt-test qt-regtest; do
  if ! grep -Fx -e "DigiWage version v$product_version" -e "DigiWage RPC client version v$product_version" "$out/$name-version.txt"; then
    echo "Missing expected DigiWage version in $name"; fail=1
  fi
done
# Version is intentionally network-neutral and must not initialize chain data.
for name in qt qt-test qt-regtest; do
  if grep -Eq 'EVM chain id|Assertion .*failed|Aborted' "$out/$name-version.txt"; then
    echo "Unexpected version path output in $name"; fail=1
  fi
done
if ! grep -Fq 'Usage:  digiwage-qt' "$out/qt-help.txt"; then
  echo "Missing GUI help output"; fail=1
fi
if find "$sandbox/chain" -mindepth 1 -print -quit | grep -q .; then
  echo "Help/version unexpectedly wrote chain data"; fail=1
fi
exit "$fail"
