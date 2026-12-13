#!/usr/bin/env python3
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.
"""Recover payments beyond the reserve keys of an older encrypted HD backup."""

from pathlib import Path
import shutil

from test_framework.test_framework import DigiwageTestFramework
from test_framework.util import (
    assert_equal,
    assert_greater_than,
    assert_raises_rpc_error,
    connect_nodes_bi,
    wait_until,
)


class EncryptedHDRecoveryTest(DigiwageTestFramework):
    def set_test_params(self):
        self.setup_clean_chain = True
        self.num_nodes = 2
        self.extra_args = [["-keypool=3"], ["-usehd=1", "-keypool=20"]]

    def run_test(self):
        passphrase = "synthetic regtest wallet"
        miner, wallet = self.nodes
        miner.generate(101)
        self.sync_all()
        chain_id = wallet.getwalletinfo()["hdchainid"]

        wallet.node_encrypt_wallet(passphrase)
        wallet = self.start_wallet()
        assert_equal(wallet.getwalletinfo()["unlocked_until"], 0)
        assert_equal(wallet.getwalletinfo()["hd_recovery_pending"], False)

        wallet_file = Path(self.options.tmpdir) / "node1" / "regtest" / "wallet.dat"
        backup_file = Path(self.options.tmpdir) / "encrypted-hd.bak"
        self.stop_node(1)
        shutil.copyfile(wallet_file, backup_file)

        wallet = self.start_wallet()
        connect_nodes_bi(self.nodes, 0, 1)
        wallet.walletpassphrase(passphrase, 120)
        addresses = [wallet.getnewaddress() for _ in range(30)]
        known_address, later_address = addresses[16], addresses[-1]
        wallet.walletlock()

        # Include a payment to the later child before the reserve-key anchor.
        payments = {}
        for address, amount, confirmations in (
            (later_address, 2, 3), (known_address, 10, 2), (later_address, 3, 1)
        ):
            txid = miner.sendtoaddress(address, amount)
            miner.generate(1)
            payments[txid] = (amount, confirmations)
        self.sync_all()
        chain_tip = miner.getbestblockhash()

        self.stop_node(1)
        shutil.copyfile(backup_file, wallet_file)
        wallet = self.start_wallet()
        assert_equal(wallet.getconnectioncount(), 0)
        assert_equal(wallet.getbestblockhash(), chain_tip)
        assert_equal(wallet.getwalletinfo()["hdchainid"], chain_id)
        assert_equal(wallet.getwalletinfo()["hd_recovery_pending"], True)
        assert_equal(wallet.getbalance(), 10)
        assert_equal(wallet.validateaddress(later_address)["ismine"], False)
        assert_raises_rpc_error(-13, "walletpassphrase", wallet.recoverhdwallet)

        assert_raises_rpc_error(-14, "passphrase entered was incorrect",
                                wallet.walletpassphrase, "incorrect", 30)
        assert_equal(wallet.getwalletinfo()["unlocked_until"], 0)
        assert_equal(wallet.getwalletinfo()["hd_recovery_pending"], True)

        wallet.walletpassphrase(passphrase, 30, True)
        staking_deadline = wallet.getwalletinfo()["unlocked_until"]
        assert_greater_than(staking_deadline, 0)
        assert_raises_rpc_error(-13, "walletpassphrase", wallet.recoverhdwallet)
        assert_raises_rpc_error(-13, "walletpassphrase", wallet.sendtoaddress, known_address, 1)
        assert_equal(wallet.getwalletinfo()["unlocked_until"], staking_deadline)
        assert_equal(wallet.getwalletinfo()["hd_recovery_pending"], True)
        wallet.walletlock()
        assert_equal(wallet.getwalletinfo()["unlocked_until"], 0)

        wallet.walletpassphrase(passphrase, 30)
        deadline = wallet.getwalletinfo()["unlocked_until"]
        assert_raises_rpc_error(-8, "max_keys", wallet.recoverhdwallet, False, 10001)
        external_index = wallet.getwalletinfo()["hdaccounts"][0]["hdexternalkeyindex"]
        assert_equal(wallet.recoverhdwallet(False, 1), {"complete": False})
        assert_equal(wallet.getwalletinfo()["unlocked_until"], deadline)
        assert_equal(wallet.getwalletinfo()["hd_recovery_pending"], True)
        assert_equal(wallet.getbalance(), 10)
        assert_equal(wallet.getwalletinfo()["hdaccounts"][0]["hdexternalkeyindex"], external_index + 1)
        self.log.info("Bounded scan left recovery pending; restarting the restored wallet")

        self.stop_node(1)
        wallet = self.start_wallet()
        assert_equal(wallet.getwalletinfo()["unlocked_until"], 0)
        assert_equal(wallet.getwalletinfo()["hd_recovery_pending"], True)
        assert_equal(wallet.getbalance(), 10)

        wallet.walletpassphrase(passphrase, 8)
        deadline = wallet.getwalletinfo()["unlocked_until"]
        assert_equal(wallet.recoverhdwallet(), {"complete": True, "transactions": 3})
        assert_equal(wallet.getwalletinfo()["unlocked_until"], deadline)
        assert_equal(wallet.getwalletinfo()["hd_recovery_pending"], False)
        assert_equal(wallet.recoverhdwallet(), {"complete": True, "transactions": 0})
        assert_equal(wallet.getrawmempool(), [])
        assert_equal(wallet.getbestblockhash(), chain_tip)

        wait_until(lambda: wallet.getwalletinfo()["unlocked_until"] == 0, timeout=12)
        assert_raises_rpc_error(-13, "walletpassphrase", wallet.sendtoaddress, known_address, 1)
        self.stop_node(1)
        wallet = self.start_wallet()
        info = wallet.getwalletinfo()
        assert_equal(info["hdchainid"], chain_id)
        assert_equal(info["unlocked_until"], 0)
        assert_equal(info["hd_recovery_pending"], False)
        assert_equal(info["keypoolsize"], 20)
        assert_equal(info["keypoolsize_hd_internal"], 20)
        assert_equal(info["txcount"], 3)
        assert_equal(wallet.getbalance(), 15)
        assert_equal(wallet.validateaddress(later_address)["ismine"], True)
        assert_equal({entry["txid"] for entry in wallet.listtransactions()}, set(payments))
        for txid, (amount, confirmations) in payments.items():
            tx = wallet.gettransaction(txid)
            assert_equal(tx["amount"], amount)
            assert_equal(tx["confirmations"], confirmations)
        self.log.info("Recovered all three confirmed payments (15 WAGE); wallet relocked and recovery stayed complete")

        # Older releases could have advanced the normal locator with no pending
        # marker. The explicit genesis replay works with a clear marker too.
        wallet.walletpassphrase(passphrase, 15)
        assert_equal(wallet.recoverhdwallet(True), {"complete": True, "transactions": 3})
        assert_equal(wallet.getwalletinfo()["hd_recovery_pending"], False)
        assert_equal(wallet.getwalletinfo()["txcount"], 3)
        wallet.walletlock()

    def start_wallet(self):
        self.start_node(1, self.extra_args[1])
        return self.nodes[1]


if __name__ == "__main__":
    EncryptedHDRecoveryTest().main()
