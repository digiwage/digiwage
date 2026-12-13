#!/usr/bin/env python3
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.
"""Exercise wallet startup with an automatically generated HD mnemonic."""

from test_framework.test_framework import DigiwageTestFramework
from test_framework.util import assert_equal, assert_greater_than


class AutomaticHDMnemonicTest(DigiwageTestFramework):
    def set_test_params(self):
        self.setup_clean_chain = True
        self.num_nodes = 1
        self.extra_args = [["-usehd=1", "-keypool=5"]]

    def run_test(self):
        node = self.nodes[0]
        initial = node.getwalletinfo()
        chain_id = initial["hdchainid"]
        assert_equal(len(chain_id), 64)
        assert_greater_than(int(chain_id, 16), 0)
        assert_equal(initial["keypoolsize"], 5)
        assert_equal(initial["keypoolsize_hd_internal"], 5)

        receiving = node.getnewaddress()
        change = node.getrawchangeaddress()
        receiving_info = node.validateaddress(receiving)
        change_info = node.validateaddress(change)
        for info, branch in ((receiving_info, "0"), (change_info, "1")):
            assert_equal(info["ismine"], True)
            assert_equal(info["hdchainid"], chain_id)
            assert_equal(info["hdkeypath"].split("/")[-2], branch)

        # The wallet unit test checks the generated BIP39 phrase and its checksum.
        # Use only public wallet identity and derivation metadata over RPC here.
        self.stop_node(0)
        self.start_node(0, self.extra_args[0])
        node = self.nodes[0]
        assert_equal(node.getwalletinfo()["hdchainid"], chain_id)
        for address, previous in ((receiving, receiving_info), (change, change_info)):
            current = node.validateaddress(address)
            assert_equal(current["ismine"], True)
            assert_equal(current["hdchainid"], chain_id)
            assert_equal(current["hdkeypath"], previous["hdkeypath"])


if __name__ == "__main__":
    AutomaticHDMnemonicTest().main()
