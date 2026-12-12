#!/usr/bin/env bash
set -euo pipefail

case "$TARGET:$HOST" in
  linux-x86_64:x86_64-pc-linux-gnu) machine='Advanced Micro Devices X86-64' ;;
  linux-arm64:aarch64-linux-gnu) machine=AArch64 ;;
  windows-x86_64:x86_64-w64-mingw32) machine= ;;
  *) echo "Unexpected target and host: $TARGET $HOST" >&2; exit 1 ;;
esac

version=2.0.1
for definition in MAJOR,2 MINOR,0 REVISION,1 BUILD,0 RC,0; do
  grep -Fx "define(_CLIENT_VERSION_${definition%,*}, ${definition#*,})" configure.ac
done
sha=$(git rev-parse HEAD)
name="digiwage-v$version-${sha:0:12}-$TARGET"

install_toolchain() {
  local -a tools=(
    autoconf automake binutils bison bsdmainutils build-essential ca-certificates
    cmake curl file flex g++-10 gcc-10 gettext gperf libtool patch perl pkg-config
    python3 xz-utils zip
  )
  if [[ $TARGET == windows-* ]]; then
    tools+=(binutils-mingw-w64-x86-64 g++-mingw-w64-x86-64-posix nsis)
  else
    tools+=(fontconfig libdbus-1-3 libfreetype6 libx11-6 libx11-xcb1 libxcb1 libxext6 python3-zmq xauth xvfb)
  fi
  sudo apt-get update
  sudo apt-get install -y --no-install-recommends "${tools[@]}"

  # Qt's qmake specs and the depends recipes call compiler names directly.
  local compiler_dir="$RUNNER_TEMP/v2-compilers"
  mkdir "$compiler_dir"
  ln -s /usr/bin/gcc-10 "$compiler_dir/gcc"
  ln -s /usr/bin/g++-10 "$compiler_dir/g++"
  case "$TARGET" in
    linux-arm64)
      ln -s /usr/bin/gcc-10 "$compiler_dir/aarch64-linux-gnu-gcc"
      ln -s /usr/bin/g++-10 "$compiler_dir/aarch64-linux-gnu-g++"
      ;;
    windows-x86_64)
      ln -s /usr/bin/x86_64-w64-mingw32-gcc-posix "$compiler_dir/$HOST-gcc"
      ln -s /usr/bin/x86_64-w64-mingw32-g++-posix "$compiler_dir/$HOST-g++"
      ;;
  esac
  export PATH="$compiler_dir:$PATH"
  printf '%s\n' "$compiler_dir" >> "$GITHUB_PATH"
  gcc --version
  g++ --version
  if [[ $TARGET != linux-x86_64 ]]; then
    "$HOST-g++" --version
  fi

  local fingerprint
  fingerprint=$( { dpkg-query -W "${tools[@]}"; gcc --version; g++ --version; } | sha256sum )
  printf 'fingerprint=%s\n' "${fingerprint%% *}" >> "$GITHUB_OUTPUT"
}

build_depends() {
  # Use the V2 recipes and their archive hashes. The Linux library recipes
  # retain shared X11/font libraries, which the package uses from the OS.
  make -C depends -j2 HOST="$HOST" linux_CFLAGS='-pipe -fcommon'
  test -s "depends/$HOST/share/config.site"
}

configure_build() {
  local prefix="$PWD/depends/$HOST"
  bash autogen.sh
  # Force the Qt version probe on MinGW, which configures without pkg-config.
  PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$prefix/share/pkgconfig" \
    CONFIG_SITE="$prefix/share/config.site" PYTHON=/usr/bin/python3 \
    ./configure --build="$(depends/config.guess)" --host="$HOST" --prefix=/usr \
      --with-gui=yes --with-qtcharts --enable-wallet --with-daemon --with-utils \
      --with-zerocoin-bignum=gmp --without-system-univalue --enable-zmq \
      --enable-tests --enable-gui-tests --disable-ccache
  grep -Fx '#define ENABLE_WALLET 1' src/config/digiwage-config.h
  grep -Fx '#define ENABLE_ZMQ 1' src/config/digiwage-config.h
  grep -Fx '#define USE_NUM_GMP 1' src/config/digiwage-config.h
  grep -Fx '#define USE_QTCHARTS 1' src/config/digiwage-config.h
  grep -Eq '^am__append_[0-9]+ = qt/test/test_digiwage-qt' src/Makefile
}

verify_version() {
  local expected="$1" output status=0
  shift
  output=$("$@" -version) || status=$?
  printf '%s\n' "$output"
  test "$status" -eq 1
  [[ $output == "$expected"* ]]
}

package_build() {
  local package="$RUNNER_TEMP/v2-package"
  local root="$package/$name"
  local suffix= ext=tar.gz binary target_binary
  if [[ $TARGET == windows-* ]]; then
    suffix=.exe
    ext=zip
  fi
  mkdir -p "$root/bin" "$root/licenses" dist
  install -m 0644 COPYING README.md "$root/"
  install -m 0644 src/leveldb/LICENSE "$root/licenses/LevelDB.txt"
  install -m 0644 src/secp256k1/COPYING "$root/licenses/secp256k1.txt"
  install -m 0644 src/univalue/COPYING "$root/licenses/UniValue.txt"
  python3 contrib/ci/v2-dependency-notices.py depends/sources "$root"
  printf '%s\n' "$sha" > "$root/SOURCE_COMMIT.txt"
  {
    printf 'Repository: https://github.com/%s\nCommit: %s\nVersion: %s\nHost: %s\n' \
      "$GITHUB_REPOSITORY" "$sha" "$version" "$HOST"
    printf 'Build: %s/%s/actions/runs/%s\n' "$GITHUB_SERVER_URL" "$GITHUB_REPOSITORY" "$GITHUB_RUN_ID"
    printf 'Source: https://github.com/%s/tree/%s\n' "$GITHUB_REPOSITORY" "$sha"
    printf 'Runner image: %s (%s)\n' "${ImageOS:-unknown}" "${ImageVersion:-unknown}"
    printf '\nCompiler\n'
    if [[ $TARGET == linux-x86_64 ]]; then
      g++ --version
    else
      "$HOST-g++" --version
    fi
  } > "$root/BUILD_INFO.txt"

  if [[ $TARGET == windows-* ]]; then
    make deploy
    test -s "digiwage-$version-win64-setup.exe"
    install -m 0755 "digiwage-$version-win64-setup.exe" "$root/"
  fi

  for binary in src/digiwaged src/digiwage-cli src/digiwage-tx src/qt/digiwage-qt; do
    test -s "$binary$suffix"
    target_binary="$root/bin/${binary##*/}$suffix"
    if [[ $TARGET == windows-* ]]; then
      if [[ -s "release/${binary##*/}$suffix" ]]; then
        # Package the same executable bytes embedded by NSIS.
        install -m 0755 "release/${binary##*/}$suffix" "$target_binary"
      else
        "$HOST-strip" --strip-unneeded -o "$target_binary" "$binary$suffix"
      fi
      "$HOST-objdump" -f "$target_binary" | tee -a "$root/BINARY_FORMAT.txt"
      "$HOST-objdump" -f "$target_binary" | grep -F 'file format pei-x86-64'
      "$HOST-objdump" -p "$target_binary" | awk '/DLL Name:/ { print }' | tee -a "$root/BINARY_FORMAT.txt"
    else
      strip --strip-unneeded -o "$target_binary" "$binary"
      chmod 0755 "$target_binary"
      readelf -h "$target_binary" | tee -a "$root/BINARY_FORMAT.txt"
      readelf -h "$target_binary" | grep -E "Machine:[[:space:]]+$machine$"
      ldd "$target_binary" | tee -a "$root/BINARY_FORMAT.txt"
    fi
  done

  if [[ $TARGET == windows-* ]]; then
    if grep -Ei 'DLL Name: (libwinpthread|libstdc\+\+|libgcc|Qt5)' "$root/BINARY_FORMAT.txt"; then
      echo 'A Windows executable requires an unbundled compiler or Qt runtime' >&2
      exit 1
    fi
    local archive="$PWD/dist/$name.$ext"
    (cd "$package" && zip -qr "$archive" "$name")
  else
    if grep -Eq 'not found|/depends/' "$root/BINARY_FORMAT.txt"; then
      echo 'A Linux executable requires an unavailable or build-local library' >&2
      exit 1
    fi
    local smoke_home
    smoke_home=$(mktemp -d)
    export HOME="$smoke_home" QT_QPA_PLATFORM=xcb
    # V2 prints its friendly version and returns 1 from these code paths.
    verify_version "DIGIWAGE Core Daemon version $version" "$root/bin/digiwaged"
    verify_version "DIGIWAGE Core RPC client version $version" "$root/bin/digiwage-cli"
    verify_version "DIGIWAGE Core version $version" xvfb-run -a "$root/bin/digiwage-qt"
    tar -C "$package" -czf "dist/$name.$ext" "$name"
  fi
  (cd dist && sha256sum "$name.$ext" > SHA256SUMS.txt && sha256sum -c SHA256SUMS.txt)
}

package_sources() {
  local stem="digiwage-v$version-${sha:0:12}-source"
  local root="$RUNNER_TEMP/$stem"
  mkdir -p "$root/core" "$root/dependencies" source-dist
  git archive "$sha" | tar -xf - -C "$root/core"
  cp depends/sources/*.tar.* "$root/dependencies/"
  install -m 0644 "$RUNNER_TEMP/v2-package/$name/DEPENDENCY_SHA256SUMS.txt" "$root/dependencies/"
  (cd "$root/dependencies" && sha256sum --check --strict DEPENDENCY_SHA256SUMS.txt)
  cp -R "$RUNNER_TEMP/v2-package/$name/licenses" "$root/licenses"
  printf '%s\n' "$sha" > "$root/SOURCE_COMMIT.txt"
  tar -C "$RUNNER_TEMP" -czf "source-dist/$stem.tar.gz" "$stem"
  (cd source-dist && sha256sum "$stem.tar.gz" > SHA256SUMS.txt)
}

case "${1:-}" in
  toolchain) install_toolchain ;;
  depends) build_depends ;;
  configure) configure_build ;;
  package) package_build ;;
  source) package_sources ;;
  *) echo 'Usage: build-v2.sh toolchain|depends|configure|package|source' >&2; exit 2 ;;
esac
