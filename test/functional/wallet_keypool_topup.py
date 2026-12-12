#!/usr/bin/env python3
# Copyright (c) 2017 The Bitcoin Core developers
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.
"""Test HD Wallet keypool restore function.

Two nodes. Node1 is under test. Node0 is providing transactions and generating blocks.

- Start node1, shutdown and backup wallet.
- Generate 110 keys (enough to drain the keypool). Store key 90 (in the initial keypool) and key 110 (beyond the initial keypool). Send funds to key 90 and key 110.
- Stop node1, restore the old wallet file while retaining the synchronized chain, and restart node1.
- Verify that node1 recovers all payments on startup before reconnecting."""
import shutil

from test_framework.test_framework import DigiwageTestFramework
from test_framework.util import (
    assert_equal,
    connect_nodes_bi,
    sync_blocks,
)

class KeypoolRestoreTest(DigiwageTestFramework):
    def set_test_params(self):
        self.setup_clean_chain = True
        self.num_nodes = 2
        self.extra_args = [['-keypool=3'], ['-keypool=100', '-usehd=1']]

    def run_test(self):
        self.tmpdir = self.options.tmpdir
        self.nodes[0].generate(101)
        self.sync_all()
        chain_id = self.nodes[1].getwalletinfo()["hdchainid"]

        self.log.info("Make backup of wallet")

        self.stop_node(1)

        shutil.copyfile(self.tmpdir + "/node1/regtest/wallet.dat", self.tmpdir + "/wallet.bak")
        self.start_node(1, self.extra_args[1])
        connect_nodes_bi(self.nodes, 0, 1)

        self.log.info("Generate keys for wallet")

        for _ in range(90):
            addr_oldpool = self.nodes[1].getnewaddress()
        for _ in range(20):
            addr_extpool = self.nodes[1].getnewaddress()

        old_info = self.nodes[1].validateaddress(addr_oldpool)
        extended_info = self.nodes[1].validateaddress(addr_extpool)
        assert_equal(old_info["hdchainid"], chain_id)
        assert_equal(extended_info["hdchainid"], chain_id)
        old_path = old_info["hdkeypath"]
        extended_path = extended_info["hdkeypath"]
        assert_equal(int(extended_path.rsplit('/', 1)[1]) - int(old_path.rsplit('/', 1)[1]), 20)

        self.log.info("Send funds to wallet")

        # One payment to the later child precedes the keypool anchor and one
        # follows it. Both must be found, without a manual keypoolrefill.
        first_payment = self.nodes[0].sendtoaddress(addr_extpool, 2)
        self.nodes[0].generate(1)
        anchor_payment = self.nodes[0].sendtoaddress(addr_oldpool, 10)
        self.nodes[0].generate(1)
        last_payment = self.nodes[0].sendtoaddress(addr_extpool, 3)
        self.nodes[0].generate(1)
        sync_blocks(self.nodes)

        self.log.info("Restart node with wallet backup")

        self.stop_node(1)

        shutil.copyfile(self.tmpdir + "/wallet.bak", self.tmpdir + "/node1/regtest/wallet.dat")

        self.log.info("Verify keypool is restored and balance is correct")

        original_tip = self.nodes[0].getbestblockhash()
        self.start_node(1, self.extra_args[1])
        assert_equal(self.nodes[1].getbestblockhash(), original_tip)
        assert_equal(self.nodes[1].getconnectioncount(), 0)

        wallet = self.nodes[1].getwalletinfo()
        assert_equal(wallet["hdchainid"], chain_id)
        assert_equal(wallet["keypoolsize"], 100)
        assert_equal(wallet["keypoolsize_hd_internal"], 100)
        assert_equal(self.nodes[1].validateaddress(addr_oldpool)["ismine"], True)
        assert_equal(self.nodes[1].validateaddress(addr_extpool)["ismine"], True)
        assert_equal(self.nodes[1].getbalance(), 15)
        for payment, amount, confirmations in (
            (first_payment, 2, 3), (anchor_payment, 10, 2), (last_payment, 3, 1)
        ):
            tx = self.nodes[1].gettransaction(payment)
            assert_equal(tx["amount"], amount)
            assert_equal(tx["confirmations"], confirmations)

        # Restored reserve keys must not be handed out again. The existing
        # V2 validateaddress RPC exposes the actual HD path and chain ID.
        new_address = self.nodes[1].getnewaddress()
        next_info = self.nodes[1].validateaddress(new_address)
        assert_equal(next_info["hdchainid"], chain_id)
        prefix, last_used = extended_path.rsplit('/', 1)
        next_prefix, next_child = next_info["hdkeypath"].rsplit('/', 1)
        assert_equal(next_prefix, prefix)
        assert_equal(int(next_child), int(last_used) + 1)
        assert new_address not in (addr_oldpool, addr_extpool)
        assert_equal(self.nodes[1].getbalance(), 15)

if __name__ == '__main__':
    KeypoolRestoreTest().main()
