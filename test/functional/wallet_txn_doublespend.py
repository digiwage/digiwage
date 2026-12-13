#!/usr/bin/env python3
# Copyright (c) 2014-2017 The Bitcoin Core developers
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.
"""Test the wallet accounts properly when there is a double-spend conflict."""

from test_framework.test_framework import DigiwageTestFramework
from test_framework.util import *
import time

class TxnMallTest(DigiwageTestFramework):
    def set_test_params(self):
        self.num_nodes = 4
        self.setup_clean_chain = True

    def add_options(self, parser):
        parser.add_option("--mineblock", dest="mine_block", default=False, action="store_true",
                          help="Test double-spend of 1-confirmed transaction")

    def setup_network(self):
        super().setup_network()
        # Stay below the PoS transition. Give the initial distribution to node 3,
        # and node 0 sixty mature ordinary rewards plus ten immature rewards.
        self.nodes[3].generate(1)
        self.sync_all()
        self.nodes[0].generate(70)
        self.sync_all()
        assert_equal(self.nodes[0].getblockcount(), 71)
        # Label the reserved mining key after mining, as in the legacy test.
        for node in self.nodes:
            node.getnewaddress("")
        self.split_network()

    def run_test(self):
        starting_balance = 60 * REGTEST_POW_REWARD
        assert_equal(self.nodes[0].getbalance(), starting_balance)
        assert_equal(self.nodes[0].getbalance(""), starting_balance)
        assert_equal(self.nodes[1].getbalance(), 0)
        assert_equal(self.nodes[2].getbalance(), 0)
        assert_equal(self.nodes[3].getbalance(), REGTEST_FIRST_COINBASE)

        # Assign coins to foo and bar accounts:
        node0_address_foo = self.nodes[0].getnewaddress("foo")
        fund_foo_txid = self.nodes[0].sendfrom("", node0_address_foo, (1219 * 5))
        fund_foo_tx = self.nodes[0].gettransaction(fund_foo_txid)

        node0_address_bar = self.nodes[0].getnewaddress("bar")
        fund_bar_txid = self.nodes[0].sendfrom("", node0_address_bar, (29 * 5))
        fund_bar_tx = self.nodes[0].gettransaction(fund_bar_txid)

        assert_equal(self.nodes[0].getbalance(""),
                     starting_balance - (1219 * 5) - (29 * 5) + fund_foo_tx["fee"] + fund_bar_tx["fee"])

        # Coins are sent to node1_address
        node1_address = self.nodes[1].getnewaddress("from0")

        # First: use raw transaction API to send 6200 WAGE to node1_address,
        # but don't broadcast:
        doublespend_fee = Decimal('-.02')
        rawtx_input_0 = {}
        rawtx_input_0["txid"] = fund_foo_txid
        rawtx_input_0["vout"] = find_output(self.nodes[0], fund_foo_txid, (1219 * 5))
        rawtx_input_1 = {}
        rawtx_input_1["txid"] = fund_bar_txid
        rawtx_input_1["vout"] = find_output(self.nodes[0], fund_bar_txid, (29 * 5))
        inputs = [rawtx_input_0, rawtx_input_1]
        change_address = self.nodes[0].getnewaddress()
        outputs = {}
        outputs[node1_address] = float(1240 * 5)
        outputs[change_address] = float((1248 * 5) - (1240 * 5) + doublespend_fee)
        rawtx = self.nodes[0].createrawtransaction(inputs, outputs)
        doublespend = self.nodes[0].signrawtransaction(rawtx)
        assert_equal(doublespend["complete"], True)

        # sendfrom checks an account balance, but coin selection is wallet-wide.
        # Restrict selection to the two outputs we actually intend to conflict with.
        def spend_only(account, outpoint, amount):
            node = self.nodes[0]
            available = [{'txid': u['txid'], 'vout': u['vout']}
                         for u in node.listunspent(0) if u['spendable']]
            assert outpoint in available
            others = [u for u in available if u != outpoint]
            assert_equal(node.lockunspent(False, others), True)
            try:
                txid = node.sendfrom(account, node1_address, amount, 0)
                vin = node.getrawtransaction(txid, 1)['vin']
                assert_equal([{'txid': i['txid'], 'vout': i['vout']} for i in vin], [outpoint])
                return txid
            finally:
                assert_equal(node.lockunspent(True), True)

        txid1 = spend_only("foo", rawtx_input_0, 40 * 5)
        txid2 = spend_only("bar", rawtx_input_1, 20 * 5)

        # Have node0 mine a block:
        if (self.options.mine_block):
            self.nodes[0].generate(1)
            sync_blocks(self.nodes[0:2])

        tx1 = self.nodes[0].gettransaction(txid1)
        tx2 = self.nodes[0].gettransaction(txid2)

        # Node0's balance includes any newly matured PoW reward, less the
        # two payments and transaction fees.
        expected = starting_balance + fund_foo_tx["fee"] + fund_bar_tx["fee"]
        if self.options.mine_block: expected += REGTEST_POW_REWARD
        expected += tx1["amount"] + tx1["fee"]
        expected += tx2["amount"] + tx2["fee"]
        assert_equal(self.nodes[0].getbalance(), expected)

        # foo and bar accounts should be debited:
        assert_equal(self.nodes[0].getbalance("foo", 0), (1219 * 5)+tx1["amount"]+tx1["fee"])
        assert_equal(self.nodes[0].getbalance("bar", 0), (29 * 5)+tx2["amount"]+tx2["fee"])

        if self.options.mine_block:
            assert_equal(tx1["bcconfirmations"], 1)
            assert_equal(tx2["bcconfirmations"], 1)
            # Node1's "from0" balance should be both transaction amounts:
            assert_equal(self.nodes[1].getbalance("from0"), -(tx1["amount"]+tx2["amount"]))
        else:
            assert_equal(tx1["bcconfirmations"], 0)
            assert_equal(tx2["bcconfirmations"], 0)

        # Now give doublespend and its parents to miner:
        self.nodes[2].sendrawtransaction(fund_foo_tx["hex"])
        self.nodes[2].sendrawtransaction(fund_bar_tx["hex"])
        doublespend_txid = self.nodes[2].sendrawtransaction(doublespend["hex"])

        # mine a block...
        self.nodes[2].generate(1)

        # Reconnect the split network, and sync chain:
        connect_nodes(self.nodes[1], 2)
        connect_nodes(self.nodes[0], 2)
        connect_nodes(self.nodes[2], 0)
        connect_nodes(self.nodes[2], 1)
        self.nodes[2].generate(1)  # Mine another block to make sure we sync
        sync_blocks(self.nodes)
        assert_equal(self.nodes[0].gettransaction(doublespend_txid)["confirmations"], 2)

        # Re-fetch transaction info:
        tx1 = self.nodes[0].gettransaction(txid1)
        tx2 = self.nodes[0].gettransaction(txid2)

        # Both transactions should be conflicted
        assert_equal(tx1["bcconfirmations"], -2)
        assert_equal(tx2["bcconfirmations"], -2)

        # Node0's total balance includes two newly matured rewards, less
        # the winning double-spend payment and fees.
        expected = starting_balance + 2 * REGTEST_POW_REWARD - (1240 * 5) + fund_foo_tx["fee"] + fund_bar_tx["fee"] + doublespend_fee
        assert_equal(self.nodes[0].getbalance(), expected)
        assert_equal(self.nodes[0].getbalance("*"), expected)

        # Final "" balance is starting_balance - amount moved to accounts - doublespend + subsidies +
        # fees (which are negative)
        assert_equal(self.nodes[0].getbalance("foo"), (1219 * 5))
        #assert_equal(self.nodes[0].getbalance("bar"), (29 * 5))
        #assert_equal(self.nodes[0].getbalance(""), starting_balance
        #                                                      -(1219 * 5)
        #                                                      -  (29 * 5)
        #                                                      -(1240 * 5)
        #                                                      + 500
        #                                                      + fund_foo_tx["fee"]
        #                                                      + fund_bar_tx["fee"]
        #                                                      + doublespend_fee)

        # Node1's "from0" account balance should be just the doublespend:
        assert_equal(self.nodes[1].getbalance("from0"), (1240 * 5))

if __name__ == '__main__':
    TxnMallTest().main()
