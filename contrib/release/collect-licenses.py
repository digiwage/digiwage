#!/usr/bin/env python3
"""Collect inventoried repository licence notices for distribution."""
from pathlib import Path
import sys

root = Path(__file__).resolve().parents[2]
paths = ['COPYING', 'contrib/debian/copyright', 'contrib/macdeploy/LICENSE', 'src/crc32c/LICENSE', 'src/crypto/ctaes/COPYING', 'src/cryptopp/License.txt', 'src/eth_client/utils/ethash/LICENSE', 'src/eth_client/utils/ethash/cmake/cable/LICENSE', 'src/eth_client/utils/libscrypt/LICENSE', 'src/leveldb/LICENSE', 'src/libff/LICENSE', 'src/minisketch/LICENSE', 'src/qt/res/fonts/LICENSE-Inter-OFL.txt', 'src/qt/res/icons/LICENSE-lucide.txt', 'src/secp256k1/COPYING', 'src/evmone/LICENSE', 'src/evmone/evmc/LICENSE']
out = Path(sys.argv[1])
parts = []
for name in paths:
    path = root / name
    if not path.is_file() or path.is_symlink():
        raise SystemExit("Missing licence notice: " + name)
    parts.append(("===== " + name + " =====\n").encode("utf-8") + path.read_bytes())
out.parent.mkdir(parents=True, exist_ok=True)
out.write_bytes(b"\n\n".join(parts) + b"\n")
