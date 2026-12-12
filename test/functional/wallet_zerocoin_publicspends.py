#!/usr/bin/env python3
# Copyright (c) 2019 The DIGIWAGE developers
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.

"""Check that DigiWage rejects new Zerocoin transactions."""

from test_framework.messages import COutPoint, CTransaction, CTxIn, FromHex, ToHex
from test_framework.test_framework import DigiwageTestFramework
from test_framework.util import assert_equal, assert_raises_rpc_error


class ZerocoinSpendTest(DigiwageTestFramework):
    def set_test_params(self):
        self.num_nodes = 1

    def run_test(self):
        node = self.nodes[0]
        # The historical wallet RPCs were removed and must stay unavailable.
        for operation in (node.mintzerocoin, node.spendzerocoinmints, node.createrawzerocoinspend):
            assert_raises_rpc_error(-32601, "Method not found", operation)

        coin = next(coin for coin in node.listunspent() if coin["spendable"])
        raw = node.createrawtransaction(
            [{"txid": coin["txid"], "vout": coin["vout"]}],
            {node.getnewaddress(): coin["amount"] - node.getnetworkinfo()["relayfee"] * 2},
        )
        mint = FromHex(CTransaction(), raw)
        mint.vout[0].scriptPubKey = bytes.fromhex("c10101")  # OP_ZEROCOINMINT
        signed = node.signrawtransaction(ToHex(mint))
        assert_equal(signed["complete"], True)
        assert_raises_rpc_error(-26, "bad-tx", node.sendrawtransaction, signed["hex"])

        spend = FromHex(CTransaction(), raw)
        spend.vin = [CTxIn(COutPoint(0, 0), bytes.fromhex("c20101"))]  # OP_ZEROCOINSPEND
        assert_raises_rpc_error(-26, "bad-tx", node.sendrawtransaction, ToHex(spend))

        # The same original output is still available for an ordinary spend.
        control = node.signrawtransaction(raw)
        assert_equal(control["complete"], True)
        txid = node.sendrawtransaction(control["hex"])
        assert txid in node.getrawmempool()


if __name__ == '__main__':
    ZerocoinSpendTest().main()
