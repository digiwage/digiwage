#!/usr/bin/env bash
set -euo pipefail

case "${TARGET:-}:${HOST:-}" in
  macos-x86_64:x86_64-apple-darwin) arch=x86_64 ;;
  macos-arm64:aarch64-apple-darwin) arch=arm64 ;;
  *) echo "Select a native DigiWage V2 macOS target and host" >&2; exit 2 ;;
esac
[[ $(uname -s) == Darwin && $(uname -m) == "$arch" ]]
[[ $(sysctl -in sysctl.proc_translated) != 1 ]]
export MACOSX_DEPLOYMENT_TARGET=13.0
export SDKROOT="$(xcrun --sdk macosx --show-sdk-path)"
sdk="$(xcrun --sdk macosx --show-sdk-version)"
prefix="$PWD/depends/$HOST"
qt_prefix="$PWD/depends/v2-macos-qt/$HOST"
qt_sources="$PWD/depends/v2-macos-qt-sources"
qt_version=5.15.19
version=$(awk -F'[, )]+' '/^define\(_CLIENT_VERSION_(MAJOR|MINOR|REVISION),/ {print $2}' configure.ac | paste -sd . -)
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
asset="digiwage-$version-$arch-apple-darwin"
jobs=${V2_BUILD_JOBS:-3}

toolchain() {
  # Use the runner's existing tools first. Do not upgrade its Homebrew
  # installation or install Python through Brew (global link conflicts).
  local entry formula tool tool_bin probe
  for entry in autoconf:autoreconf automake:automake libtool:glibtoolize pkgconf:pkg-config; do
    formula=${entry%%:*}
    tool=${entry#*:}
    if ! command -v "$tool" >/dev/null 2>&1; then
      tool_bin="$(brew --prefix "$formula")/bin"
      if [[ ! -x "$tool_bin/$tool" ]]; then
        HOMEBREW_NO_AUTO_UPDATE=1 HOMEBREW_NO_INSTALL_UPGRADE=1 brew install "$formula"
      fi
      test -x "$tool_bin/$tool"
      export PATH="$tool_bin:$PATH"
      printf '%s\n' "$tool_bin" >> "$GITHUB_PATH"
    fi
    command -v "$tool" >/dev/null
  done
  hash -r
  python3 -c 'import asyncore, platform, sys; assert sys.version_info[:2] == (3, 11); assert platform.machine() == sys.argv[1]' "$arch"
  test -d "$SDKROOT"
  # GITHUB_ENV is consumed by subsequent workflow steps, including make.
  printf 'SDKROOT=%s\nMACOSX_DEPLOYMENT_TARGET=%s\n' "$SDKROOT" "$MACOSX_DEPLOYMENT_TARGET" >> "$GITHUB_ENV"
  probe=$(mktemp "$RUNNER_TEMP/v2-macos-probe.XXXXXXXX")
  printf '#include <arpa/inet.h>\nint main() { return 0; }\n' | xcrun clang -arch "$arch" -isysroot "$SDKROOT" -x c - -o "$probe"
  [[ $(lipo -archs "$probe") == "$arch" ]]
  "$probe"
  printf '#include <string>\n#include <iosfwd>\nint main() { std::string s; return s.size(); }\n' | xcrun clang++ -arch "$arch" -isysroot "$SDKROOT" -stdlib=libc++ -x c++ - -o "$probe"
  [[ $(lipo -archs "$probe") == "$arch" ]]
  "$probe"
  rm -f "$probe"
  {
    uname -m
    sw_vers
    xcode-select -p
    xcrun clang --version
    xcrun --sdk macosx --show-sdk-build-version
    printf '%s\n' "$SDKROOT" "$sdk" "$MACOSX_DEPLOYMENT_TARGET" "$qt_prefix"
    find "$SDKROOT" -maxdepth 1 -name 'SDKSettings.*' -exec shasum -a 256 {} +
    for tool in autoreconf automake glibtoolize pkg-config python3; do
      command -v "$tool"
      "$tool" --version
    done
  } | tee "$RUNNER_TEMP/v2-macos-toolchain.txt"
  printf 'fingerprint=%s\n' "$(shasum -a 256 "$RUNNER_TEMP/v2-macos-toolchain.txt" | awk '{print $1}')" >> "$GITHUB_OUTPUT"
}

build_depends() {
  [[ $(depends/config.guess) == "$HOST"* ]]
  make -C depends -j"$jobs" BUILD="$HOST" HOST="$HOST" V2_NATIVE_MACOS=1 NO_QT=1 \
    OSX_MIN_VERSION="$MACOSX_DEPLOYMENT_TARGET" HOST_ID_SALT="$sdk-$SDKROOT"
  test -s "$prefix/share/config.site"
  test -s "$prefix/lib/libdb_cxx-4.8.a"
  test -x "$prefix/native/bin/protoc"
}

build_qt() {
  local module archive digest qt_work="$RUNNER_TEMP/v2-qt-$arch"
  mkdir -p "$qt_sources"
  while read -r digest archive; do
    if ! (cd "$qt_sources" && printf '%s  %s\n' "$digest" "$archive" | shasum -a 256 -c -); then
      curl --fail --silent --show-error --location --proto '=https' --retry 3 \
        "https://download.qt.io/archive/qt/5.15/$qt_version/submodules/$archive" -o "$qt_sources/$archive.part"
      (cd "$qt_sources" && printf '%s  %s.part\n' "$digest" "$archive" | shasum -a 256 -c -)
      mv "$qt_sources/$archive.part" "$qt_sources/$archive"
    fi
  done < contrib/ci/v2-macos-qt.sha256
  if [[ ! -f "$qt_prefix/.v2-complete" ]]; then
    mkdir -p "$qt_work" "$qt_prefix"
    for module in qtbase qtsvg qtcharts qttools qttranslations; do
      mkdir -p "$qt_work/$module"
      tar -xf "$qt_sources/$module-everywhere-opensource-src-$qt_version.tar.xz" -C "$qt_work/$module" --strip-components=1
    done
    (
      local configure_log="$PWD/test/ci-macos/qt-config.log"
      mkdir -p "$(dirname "$configure_log")"
      cd "$qt_work/qtbase"
      trap 'if [[ -f config.log ]]; then cp config.log "$configure_log"; fi' EXIT
      # qmake's Apple mkspec is also read when building the add-on modules.
      printf '\nQMAKE_MACOSX_DEPLOYMENT_TARGET = %s\n' "$MACOSX_DEPLOYMENT_TARGET" >> mkspecs/macx-clang/qmake.conf
      # The SDK no longer ships AGL. Cocoa uses the OpenGL framework directly.
      if [[ ! -d "$SDKROOT/System/Library/Frameworks/AGL.framework/Headers" ]]; then
        sed -i '' -e '/AGL.framework/d' -e 's/ -framework AGL//' \
          -e '/OpenGL.framework\/Headers/s/ \\$//' mkspecs/common/mac.conf
      fi
      OPENSSL_LIBS="$prefix/lib/libssl.a $prefix/lib/libcrypto.a" \
        ./configure -prefix "$qt_prefix" -opensource -confirm-license -release -shared \
          -nomake examples -nomake tests -no-dbus -no-icu -openssl-linked -I "$prefix/include"
      make -j"$jobs"
      make install
    )
    for module in qtsvg qtcharts qttools qttranslations; do
      (
        cd "$qt_work/$module"
        "$qt_prefix/bin/qmake" "QMAKE_MACOSX_DEPLOYMENT_TARGET=$MACOSX_DEPLOYMENT_TARGET"
        make -j"$jobs"
        make install
      )
    done
    touch "$qt_prefix/.v2-complete"
  fi
  test -x "$qt_prefix/bin/macdeployqt"
  test -x "$qt_prefix/bin/lrelease"
  [[ $("$qt_prefix/bin/qmake" -query QT_VERSION) == "$qt_version" ]]
  [[ $(lipo -archs "$qt_prefix/bin/qmake") == "$arch" ]]
}

configure_core() {
  bash autogen.sh
  # The unbundled Qt test executable needs its own build-time framework
  # search path. Do not add this absolute path to the distributed wallet.
  local qt_test_libs
  qt_test_libs=$(PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$prefix/share/pkgconfig:$qt_prefix/lib/pkgconfig" pkg-config --libs Qt5Test)
  QT_TEST_LIBS="$qt_test_libs -Wl,-rpath,$qt_prefix/lib" \
  PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$prefix/share/pkgconfig:$qt_prefix/lib/pkgconfig" \
    CONFIG_SITE="$prefix/share/config.site" PYTHON="$(command -v python3)" \
    CPPFLAGS="-isysroot $SDKROOT ${CPPFLAGS:-}" LDFLAGS="-isysroot $SDKROOT ${LDFLAGS:-}" \
    ./configure --build="$HOST" --host="$HOST" --with-gui=yes \
      --with-qtcharts --without-qtdbus --with-qt-bindir="$qt_prefix/bin" \
      --with-qt-plugindir="$qt_prefix/plugins" --with-qt-translationdir="$qt_prefix/translations" \
      --with-protoc-bindir="$prefix/native/bin" --enable-wallet --with-daemon --with-utils \
      --with-zerocoin-bignum=gmp --without-system-univalue --enable-zmq \
      --enable-tests --enable-gui-tests --disable-ccache
  for feature in ENABLE_WALLET ENABLE_ZMQ USE_NUM_GMP USE_QTCHARTS; do
    grep -Fx "#define $feature 1" src/config/digiwage-config.h
  done
  grep -Eq '^am__append_[0-9]+ = qt/test/test_digiwage-qt' src/Makefile
}

retain_candidate() {
  local stage="$RUNNER_TEMP/v2-macos-candidate" sha
  sha=$(git rev-parse HEAD)
  [[ $sha == "${GITHUB_SHA:-$sha}" ]]
  mkdir -p "$stage"
  printf 'commit=%s\narchitecture=%s\nversion=%s\nstatus=unverified\n' \
    "$sha" "$arch" "$version" > "$stage/CANDIDATE_BUILD.txt"
  tar -czf "$stage/$asset-unverified.tar.gz" -C "$PWD" \
    src/digiwaged src/digiwage-cli src/digiwage-tx src/qt/digiwage-qt share/qt/Info.plist \
    -C "$stage" CANDIDATE_BUILD.txt
}

package_core() {
  local parent="$RUNNER_TEMP/v2-macos-package" root app binary archive sha
  sha=$(git rev-parse HEAD)
  [[ $sha == "${GITHUB_SHA:-$sha}" ]]
  root="$parent/$asset"
  app="$root/DigiWage-Qt.app"
  mkdir -p "$root/bin" "$root/licenses" dist
  make appbundle
  ditto DIGIWAGE-Qt.app "$app"
  /usr/libexec/PlistBuddy -c "Set :LSMinimumSystemVersion $MACOSX_DEPLOYMENT_TARGET" "$app/Contents/Info.plist"
  /usr/libexec/PlistBuddy -c "Set :LSArchitecturePriority:0 $arch" "$app/Contents/Info.plist"
  "$qt_prefix/bin/macdeployqt" "$app" -always-overwrite -no-strip -verbose=2
  mkdir -p "$app/Contents/Resources/translations"
  cp "$qt_prefix/translations"/*.qm "$app/Contents/Resources/translations/"
  printf 'Translations = Resources/translations\n' >> "$app/Contents/Resources/qt.conf"
  for binary in digiwaged digiwage-cli digiwage-tx; do
    install -m 0755 "src/$binary" "$root/bin/$binary"
    codesign --force --sign - "$root/bin/$binary"
  done
  install -m 0644 COPYING README.md "$root/"
  install -m 0644 src/leveldb/LICENSE "$root/licenses/LevelDB.txt"
  install -m 0644 src/secp256k1/COPYING "$root/licenses/secp256k1.txt"
  install -m 0644 src/univalue/COPYING "$root/licenses/UniValue.txt"
  python3 contrib/ci/v2-dependency-notices.py depends/sources "$root" "$qt_sources"
  printf '%s\n' "$sha" > "$root/SOURCE_COMMIT.txt"
  printf 'commit=%s\narchitecture=%s\nversion=%s\nminimum_macos=%s\nsigning=ad-hoc\nnotarized=false\n' \
    "$sha" "$arch" "$version" "$MACOSX_DEPLOYMENT_TARGET" > "$root/MACOS_BUILD.txt"

  python3 contrib/ci/verify-v2-macos.py "$root" "$arch" "$version" --commit "$sha" --sign | tee "$root/BINARY_FORMAT.txt"

  COPYFILE_DISABLE=1 tar -C "$parent" -czf "dist/$asset.tar.gz" "$asset"
  local extract
  extract=$(mktemp -d "$RUNNER_TEMP/v2-macos-tar.XXXXXXXX")
  tar -xzf "dist/$asset.tar.gz" -C "$extract"
  python3 contrib/ci/verify-v2-macos.py "$extract/$asset" "$arch" "$version" --commit "$sha"

  archive="$PWD/dist/$asset.dmg"
  hdiutil create -fs HFS+ -format UDZO -volname "DigiWage $version $arch" -srcfolder "$root" "$archive"
  hdiutil verify "$archive"
  (
    mountpoint=$(mktemp -d "$RUNNER_TEMP/v2-macos-dmg.XXXXXXXX")
    hdiutil attach -readonly -nobrowse -mountpoint "$mountpoint" "$archive"
    trap 'hdiutil detach "$mountpoint"' EXIT
    python3 contrib/ci/verify-v2-macos.py "$mountpoint" "$arch" "$version" --commit "$sha"
    hdiutil detach "$mountpoint"
    trap - EXIT
  )
  install -m 0644 "$root/MACOS_BUILD.txt" dist/
  (cd dist && shasum -a 256 "$asset.dmg" "$asset.tar.gz" MACOS_BUILD.txt > SHA256SUMS.txt && shasum -a 256 -c SHA256SUMS.txt)
}

functional_tests() {
  # Python's ctypes needs a dynamic image of the same pinned libcrypto.
  # This test-only image stays outside the distributable package.
  export V2_TEST_LIBCRYPTO="$RUNNER_TEMP/v2-regtest-libcrypto.dylib"
  xcrun clang -arch "$arch" -dynamiclib "-Wl,-force_load,$prefix/lib/libcrypto.a" \
    -o "$V2_TEST_LIBCRYPTO"
  [[ $(lipo -archs "$V2_TEST_LIBCRYPTO") == "$arch" ]]
  codesign --force --sign - "$V2_TEST_LIBCRYPTO"
  python3 -c 'import asyncore, ctypes, os; ctypes.CDLL(os.environ["V2_TEST_LIBCRYPTO"]).EC_KEY_new_by_curve_name'
  mkdir -p test/ci-functional
  python3 test/functional/test_runner.py --jobs=3 --fail-on-skipped --combinedlogslen=100 \
    --tmpdirprefix="$PWD/test/ci-functional"
}

package_sources() {
  local stem="digiwage-$version-$arch-apple-darwin-dependencies" root sha
  sha=$(git rev-parse HEAD)
  [[ $sha == "${GITHUB_SHA:-$sha}" ]]
  root="$RUNNER_TEMP/$stem"
  mkdir -p "$root/dependencies" source-dist
  cp depends/sources/*.tar.* "$qt_sources"/*.tar.* "$root/dependencies/"
  install -m 0644 "$RUNNER_TEMP/v2-macos-package/$asset/DEPENDENCY_SHA256SUMS.txt" "$root/dependencies/"
  (cd "$root/dependencies" && shasum -a 256 -c DEPENDENCY_SHA256SUMS.txt)
  printf '%s\n' "$sha" > "$root/SOURCE_COMMIT.txt"
  tar -C "$RUNNER_TEMP" -czf "source-dist/$stem.tar.gz" "$stem"
  (cd source-dist && shasum -a 256 "$stem.tar.gz" > SHA256SUMS.txt)
}

case "${1:-}" in
  toolchain) toolchain ;;
  depends) build_depends; build_qt ;;
  configure) configure_core ;;
  candidate) retain_candidate ;;
  package) package_core ;;
  source) package_sources ;;
  functional) functional_tests ;;
  *) echo 'Usage: build-v2-macos.sh toolchain|depends|configure|candidate|package|source|functional' >&2; exit 2 ;;
esac
