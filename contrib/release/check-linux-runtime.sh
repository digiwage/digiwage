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
          libfontconfig1 libfreetype6 libdbus-1-3)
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
# No wallet, daemon startup or real network access is requested by --version.
record daemon-version timeout 30s src/digiwaged --version
record cli-version timeout 30s src/digiwage-cli --version
record qt-version timeout 30s env QT_QPA_PLATFORM=offscreen src/qt/digiwage-qt --version
for name in daemon cli qt; do
  if ! test -s "$out/$name-version.txt"; then fail=1; fi
done
exit "$fail"
