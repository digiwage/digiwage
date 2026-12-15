#!/usr/bin/env python3
# Copyright (c) 2026 The DigiWage developers
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.
"""Test SegWit behaviour before and after its activation height.

Before activation (the contract fork on mainnet):
- the mempool refuses transactions carrying witness data (no-witness-yet),
  so stakers never build a block that would be rejected;
- the mempool refuses outputs to witness programs, which anyone could spend
  until activation (witness-output-before-activation);
- the wallet hands out and pays only legacy addresses;
- blocks keep being produced.

After activation SegWit addresses, payments and spends work normally.
"""

from decimal import Decimal

from test_framework.address import key_to_p2wpkh
from test_framework.digiwageconfig import COINBASE_MATURITY
from test_framework.messages import CTxInWitness, tx_from_hex
from test_framework.test_framework import BitcoinTestFramework
from test_framework.util import (
    assert_equal,
    assert_raises_rpc_error,
    softfork_active,
)

SEGWIT_HEIGHT = COINBASE_MATURITY + 100
NO_SEGWIT_ADDRESS = "SegWit and Taproot addresses can only be used after the v3 fork"
NO_SEGWIT_PAYMENT = "Sending to SegWit and Taproot addresses is only possible after the v3 fork"


class DigiWageSegwitActivationTest(BitcoinTestFramework):
    def add_options(self, parser):
        self.add_wallet_options(parser)

    def set_test_params(self):
        self.num_nodes = 1
        self.setup_clean_chain = True
        self.extra_args = [[f"-testactivationheight=segwit@{SEGWIT_HEIGHT}"]]

    def skip_test_if_missing_module(self):
        self.skip_if_no_wallet()

    def run_test(self):
        node = self.nodes[0]
        self.generate(node, COINBASE_MATURITY + 10)
        assert not softfork_active(node, "segwit")

        legacy = node.getnewaddress()
        pubkey = node.getaddressinfo(legacy)["pubkey"]
        segwit_address = key_to_p2wpkh(pubkey)

        self.log.info("Before activation the wallet only uses legacy addresses")
        info = node.getaddressinfo(legacy)
        assert not info["iswitness"] and not info["isscript"]
        for address_type in ("p2sh-segwit", "bech32"):
            assert_raises_rpc_error(None, NO_SEGWIT_ADDRESS, node.getnewaddress, "", address_type)
            assert_raises_rpc_error(None, NO_SEGWIT_ADDRESS, node.getrawchangeaddress, address_type)

        self.log.info("Before activation the wallet refuses to pay a SegWit address")
        assert_raises_rpc_error(None, NO_SEGWIT_PAYMENT, node.sendtoaddress, segwit_address, 1)

        self.log.info("Before activation the mempool refuses outputs to witness programs")
        utxo = node.listunspent()[0]
        raw = node.createrawtransaction(
            [{"txid": utxo["txid"], "vout": utxo["vout"]}],
            {segwit_address: utxo["amount"] - Decimal("0.01")},
        )
        signed = node.signrawtransactionwithwallet(raw)["hex"]
        assert_raises_rpc_error(-26, "witness-output-before-activation", node.sendrawtransaction, signed)

        self.log.info("Before activation the mempool refuses transactions with witness data")
        raw = node.createrawtransaction(
            [{"txid": utxo["txid"], "vout": utxo["vout"]}],
            {legacy: utxo["amount"] - Decimal("0.01")},
        )
        tx = tx_from_hex(node.signrawtransactionwithwallet(raw)["hex"])
        witness = CTxInWitness()
        witness.scriptWitness.stack = [b"\x01"]
        tx.wit.vtxinwit = [witness]
        assert_raises_rpc_error(-26, "no-witness-yet", node.sendrawtransaction, tx.serialize_with_witness().hex())

        self.log.info("Blocks keep being produced and the mempool stays clean")
        height = node.getblockcount()
        self.generate(node, 1)
        assert_equal(node.getblockcount(), height + 1)
        assert_equal(node.getrawmempool(), [])

        self.log.info("Activate SegWit")
        self.generate(node, SEGWIT_HEIGHT - 1 - node.getblockcount())
        assert softfork_active(node, "segwit")

        self.log.info("After activation SegWit addresses, payments and spends work")
        bech32 = node.getnewaddress("", "bech32")
        assert node.getaddressinfo(bech32)["iswitness"]
        txid = node.sendtoaddress(bech32, 10)
        self.generate(node, 1)
        assert_equal(node.gettransaction(txid)["confirmations"], 1)

        # Spend the SegWit output: the spend carries witness data.
        spend_from = [u for u in node.listunspent() if u["address"] == bech32]
        assert_equal(len(spend_from), 1)
        raw = node.createrawtransaction(
            [{"txid": spend_from[0]["txid"], "vout": spend_from[0]["vout"]}],
            {node.getnewaddress("", "bech32"): Decimal("9.99")},
        )
        signed = node.signrawtransactionwithwallet(raw)
        assert signed["complete"]
        assert tx_from_hex(signed["hex"]).wit.vtxinwit[0].scriptWitness.stack
        spend_txid = node.sendrawtransaction(signed["hex"])
        self.generate(node, 1)
        assert_equal(node.gettransaction(spend_txid)["confirmations"], 1)


if __name__ == '__main__':
    DigiWageSegwitActivationTest().main()
