#!/usr/bin/env python3
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.
"""Never replace an existing wallet dump or follow an existing symlink."""

import os
import stat
from pathlib import Path
from test_framework.test_framework import DigiwageTestFramework
from test_framework.util import assert_equal, assert_raises_rpc_error


class ExclusiveWalletDumpTest(DigiwageTestFramework):
    def set_test_params(self):
        self.num_nodes = 1
        self.setup_clean_chain = True

    def run_test(self):
        node = self.nodes[0]
        root = Path(self.options.tmpdir) / 'node0'
        destination = root / 'wallet-exclusive.dump'
        marker = b'existing backup must remain unchanged\n'
        destination.write_bytes(marker)
        assert_raises_rpc_error(-8, 'already exists', node.dumpwallet, str(destination))
        assert_equal(destination.read_bytes(), marker)
        destination.unlink()
        result = node.dumpwallet(str(destination))
        assert_equal(result['filename'], str(destination.absolute()))
        original = destination.read_bytes()
        assert original.startswith(b'# Wallet dump created by DIGIWAGE')
        assert b'# End of dump' in original
        assert_raises_rpc_error(-8, 'already exists', node.dumpwallet, str(destination))
        assert destination.read_bytes() == original
        if os.name == 'posix':
            assert_equal(stat.S_IMODE(destination.stat().st_mode) & 0o077, 0)
            link = root / 'wallet-exclusive-link.dump'
            link.symlink_to(destination)
            assert_raises_rpc_error(-8, 'already exists', node.dumpwallet, str(link))
            assert destination.read_bytes() == original
            assert link.is_symlink()
            link.unlink()
            missing = root / 'missing-target.dump'
            link.symlink_to(missing)
            assert_raises_rpc_error(-8, 'already exists', node.dumpwallet, str(link))
            assert not missing.exists()
            assert link.is_symlink()


if __name__ == '__main__':
    ExclusiveWalletDumpTest().main()
