#!/usr/bin/env bash
set -euo pipefail
case "${1:-}" in
  digiwage_wrc20|digiwage_segwit_activation|digiwage_evm_constantinople_activation|digiwage_evm_london_activation|digiwage_evm_shanghai_activation) suite="$1";;
  *) echo 'Unknown functional suite' >&2; exit 2;;
esac
mkdir -p linux-runtime-evidence
home="$(mktemp -d)"
trap 'rm -rf -- "$home"' EXIT
sudo timeout --signal=TERM --kill-after=30s 1800s \
  unshare --net --pid --fork --mount-proc --kill-child=SIGKILL -- \
  bash -ec 'ip link set lo up; exec runuser -u "$1" -- "${@:2}"' isolated "$(id -un)" \
  env -i PATH=/usr/bin:/bin HOME="$home" LC_ALL=C PYTHONUNBUFFERED=1 \
  python3 "test/functional/$suite.py" --legacy-wallet --configfile="$PWD/test/config.ini" \
  2>&1 | tee "linux-runtime-evidence/$suite.log"
grep -Fq 'Tests successful' "linux-runtime-evidence/$suite.log"
