#!/usr/bin/env python3
# Copyright (c) 2019 The DIGIWAGE developers
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.

"""Check Proof-of-Stake reorganization with conflicting wallet spends."""

from test_framework.test_framework import DigiwageTestFramework
from test_framework.util import (
    assert_equal,
    assert_greater_than,
    connect_nodes_clique,
    disconnect_nodes,
    set_node_times,
    sync_blocks,
)


class ReorgStakeTest(DigiwageTestFramework):
    def set_test_params(self):
        self.num_nodes = 3

    def setup_chain(self):
        self._initialize_chain(toPosPhase=True)
        self.enable_mocktime()

    def run_test(self):
        node_a, node_b, spender = self.nodes
        self.sync_all()
        common_tip = node_a.getbestblockhash()
        height = node_a.getblockcount()
        block_time = max(self.mocktime, node_a.getblock(common_tip)["time"] + 60)
        set_node_times(self.nodes, block_time)

        # Spend one mature wallet output to different destinations on the two
        # branches. This fixture uses ordinary DigiWage outputs.
        coin = next(coin for coin in spender.listunspent() if coin["spendable"])
        inputs = [{"txid": coin["txid"], "vout": coin["vout"]}]
        outputs = [node_a.getnewaddress(), node_b.getnewaddress()]
        amount = coin["amount"] - node_a.getnetworkinfo()["relayfee"] * 2
        signed = []
        for destination in outputs:
            raw = spender.createrawtransaction(inputs, {destination: amount})
            result = spender.signrawtransaction(raw)
            assert_equal(result["complete"], True)
            signed.append(result["hex"])

        for i, node in enumerate(self.nodes):
            for j in range(self.num_nodes):
                if i != j:
                    disconnect_nodes(node, j)

        initial_unspent = {(coin["txid"], coin["vout"]) for coin in node_a.listunspent()}
        losing_txid = node_a.sendrawtransaction(signed[0])
        self.generate_pos(0, block_time)
        losing_tip = node_a.getbestblockhash()
        assert_equal(node_a.getblockcount(), height + 1)
        losing_block = node_a.getblock(losing_tip)
        assert losing_txid in losing_block["tx"]
        coinstake = node_a.getrawtransaction(losing_block["tx"][1], True)
        assert_equal(coinstake["vout"][0]["scriptPubKey"]["hex"], "")
        stake_input = (coinstake["vin"][0]["txid"], coinstake["vin"][0]["vout"])
        assert stake_input in initial_unspent
        assert_equal(node_a.gettxout(*stake_input), None)

        set_node_times(self.nodes, block_time)
        winning_txid = node_b.sendrawtransaction(signed[1])
        next_time = self.generate_pos(1, block_time)
        winning_block = node_b.getblock(node_b.getbestblockhash())
        assert winning_txid in winning_block["tx"]
        self.generate_pos(1, next_time)
        winning_tip = node_b.getbestblockhash()
        assert_equal(node_b.getblockcount(), height + 2)

        connect_nodes_clique(self.nodes)
        sync_blocks(self.nodes)
        assert_equal(node_a.getbestblockhash(), winning_tip)
        assert_equal(spender.getbestblockhash(), winning_tip)
        assert_equal(node_a.getblock(losing_tip)["confirmations"], -1)
        assert_greater_than(spender.gettransaction(winning_txid)["confirmations"], 0)
        assert node_a.gettransaction(losing_txid)["confirmations"] <= 0
        assert node_a.gettxout(*stake_input) is not None


if __name__ == '__main__':
    ReorgStakeTest().main()
