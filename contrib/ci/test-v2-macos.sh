#!/usr/bin/env bash
set -euo pipefail

root="$1"
[[ -d "$root/bin" ]]
root="$(cd "$root" && pwd)"
scratch=$(mktemp -d "$RUNNER_TEMP/v2-native-regtest.XXXXXXXX")
# Legacy startup calls GetDefaultDataDir() even when -datadir is supplied.
mkdir -p "$scratch/daemon" "$scratch/qt" "$scratch/home/Library/Application Support" test/ci-macos
export HOME="$scratch/home" CFFIXED_USER_HOME="$scratch/home"
unset QT_PLUGIN_PATH QT_QPA_PLATFORM_PLUGIN_PATH DYLD_LIBRARY_PATH DYLD_FRAMEWORK_PATH \
  DYLD_FALLBACK_LIBRARY_PATH DYLD_FALLBACK_FRAMEWORK_PATH DYLD_INSERT_LIBRARIES
cli="$root/bin/digiwage-cli"
pid=
current=
cleanup() {
  if [[ -n $pid ]]; then
    "$cli" -regtest -datadir="$current" -rpcport="$port" stop >/dev/null 2>&1 || kill "$pid" 2>/dev/null || true
    wait "$pid" 2>/dev/null || true
  fi
  for node in daemon qt; do
    if [[ -f "$scratch/$node/regtest/debug.log" ]]; then
      cp "$scratch/$node/regtest/debug.log" "test/ci-macos/$node-debug.log"
    fi
  done
}
trap cleanup EXIT
port=$(python3 -c 'import socket; s=socket.socket(); s.bind(("127.0.0.1",0)); print(s.getsockname()[1])')
rpc() { "$cli" -regtest -datadir="$current" -rpcport="$port" "$@"; }
flags=(-regtest -server=1 -listen=0 -maxconnections=0 -dnsseed=0 -discover=0 -listenonion=0 -upnp=0 -staking=0 "-rpcport=$port")
ready() {
  for ((attempt=0; attempt<120; attempt++)); do
    if rpc getblockchaininfo > "test/ci-macos/$name-chain.json" 2>/dev/null; then
      python3 -c 'import json,sys; assert json.load(open(sys.argv[1]))["chain"]=="regtest"' "test/ci-macos/$name-chain.json"
      return
    fi
    kill -0 "$pid" || return 1
    sleep 1
  done
  return 1
}
finish() {
  rpc stop
  wait "$pid"
  pid=
}

name=daemon
current="$scratch/daemon"
"$root/bin/digiwaged" "${flags[@]}" -datadir="$current" -usehd=1 -keypool=5 > test/ci-macos/daemon.log 2>&1 &
pid=$!
ready
rpc getwalletinfo | python3 -c 'import json,sys; w=json.load(sys.stdin); assert w["keypoolsize"]==5 and w["keypoolsize_hd_internal"]==5 and len(w["hdchainid"])==64'
address=$(rpc getnewaddress)
rpc validateaddress "$address" | python3 -c 'import json,sys; assert json.load(sys.stdin)["ismine"]'
finish

# A missing wallet opens the interactive welcome tutorial before Qt starts RPC.
# Create the smoke test wallet with the packaged daemon, then reopen it in Qt.
name=qt-bootstrap
current="$scratch/qt"
"$root/bin/digiwaged" "${flags[@]}" -datadir="$current" -usehd=0 -keypool=5 > test/ci-macos/qt-bootstrap.log 2>&1 &
pid=$!
ready
qt_address=$(rpc getnewaddress)
finish
test -s "$current/regtest/wallet.dat"

name=qt
qt="$root/DigiWage-Qt.app/Contents/MacOS/DIGIWAGE-Qt"
version=$(sed -n 's/^version=//p' "$root/MACOS_BUILD.txt")
version_exit=0
QT_QPA_PLATFORM=cocoa "$qt" -lang=en -version > test/ci-macos/qt-version.log 2>&1 || version_exit=$?
[[ $version_exit == 1 ]]
python3 -c 'import re,sys; assert re.search(r"version v?" + re.escape(sys.argv[1]) + r"(?:[.\s+-]|$)", open(sys.argv[2]).read())' \
  "$version" test/ci-macos/qt-version.log
QT_QPA_PLATFORM=cocoa "$qt" "${flags[@]}" \
  -datadir="$current" -usehd=0 -keypool=5 -choosedatadir=0 -splash=0 -min > test/ci-macos/qt.log 2>&1 &
pid=$!
ready
rpc getwalletinfo >/dev/null
rpc validateaddress "$qt_address" | python3 -c 'import json,sys; assert json.load(sys.stdin)["ismine"]'
finish
