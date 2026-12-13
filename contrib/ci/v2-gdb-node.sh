#!/usr/bin/env bash
# CI-only wrapper: inspect the existing regtest test under GDB, without
# changing its assertions or uploading core dumps or wallet files.
set -euo pipefail
: "${V2_GDB_DAEMON:?Set the exact build-tree daemon}"
: "${V2_GDB_LOG_DIR:?Set the diagnostic output directory}"
test -x "$V2_GDB_DAEMON"
test -d "$V2_GDB_LOG_DIR"
exec gdb -nx --batch --return-child-result \
  -ex 'set pagination off' \
  -ex 'set confirm off' \
  -ex 'set disable-randomization off' \
  -ex 'set print frame-arguments none' \
  -ex 'handle SIGPIPE nostop noprint pass' \
  -ex 'handle SIGTERM nostop noprint pass' \
  -ex run \
  -ex 'thread apply all bt 24' \
  --args "$V2_GDB_DAEMON" -regtest "$@" \
  > "$V2_GDB_LOG_DIR/gdb-$$.log" 2>&1
