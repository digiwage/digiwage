#!/usr/bin/env python3
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.
"""An exhausted non-HD keypool must not break wallet information RPCs."""

from test_framework.test_framework import DigiwageTestFramework
from test_framework.util import assert_equal, REGTEST_FIRST_COINBASE


class EmptyKeypoolTest(DigiwageTestFramework):
    def set_test_params(self):
        self.num_nodes = 1
        self.setup_clean_chain = True
        self.extra_args = [['-keypool=1', '-usehd=0']]

    def run_test(self):
        node = self.nodes[0]
        assert_equal(node.getwalletinfo()['keypoolsize'], 1)
        node.generate(1)
        node.getnewaddress()
        now = 1600000000
        node.setmocktime(now)
        info = node.getwalletinfo()
        assert_equal(info['keypoolsize'], 0)
        assert_equal(info['keypoololdest'], now)
        assert_equal(node.getinfo()['keypoololdest'], now)
        assert_equal(info['balance'], 0)
        assert_equal(info['immature_balance'], REGTEST_FIRST_COINBASE)
        node.keypoolrefill(1)
        info = node.getwalletinfo()
        assert_equal(info['keypoolsize'], 1)
        assert_equal(info['balance'], 0)
        assert_equal(info['immature_balance'], REGTEST_FIRST_COINBASE)


if __name__ == '__main__':
    EmptyKeypoolTest().main()
