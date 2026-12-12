#!/usr/bin/env python3
# Copyright (c) 2019 The DIGIWAGE developers
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.

"""
Covers various scenarios of PoS blocks where the coinstake input is already spent
(either in a previous block, in a "future" block, or in the same block being staked).
Two nodes: nodes[0] moves the chain and checks the spam blocks, nodes[1] sends them.
Spend txes sent from nodes[1] are received by nodes[0]
Start with the PoW chache: 200 blocks.
For each test, nodes[1] sends 3 blocks.

The shared chain reaches height 330, after modifier V2 activation.
1. Reject blocks that spend their stake input again in the same block.
2. Reject blocks that stake an input already spent on the active chain.
3. Accept a higher-work fork that spends an input unspent at the fork point.
   Reject a child reusing that stake input, then accept a child with a fresh input.
"""

from io import BytesIO

from test_framework.authproxy import JSONRPCException
from test_framework.messages import COutPoint
from test_framework.test_framework import DigiwageTestFramework
from test_framework.util import (
    sync_blocks,
    assert_equal,
    assert_greater_than,
    bytes_to_hex_str,
    set_node_times
)


class FakeStakeTest(DigiwageTestFramework):
    FORK_HEIGHT = 330

    def set_test_params(self):
        self.num_nodes = 2
        # nodes[0] moves the chain and checks the spam blocks, nodes[1] sends them

    def setup_chain(self):
        # Start with PoW cache: 200 blocks
        self._initialize_chain()
        self.enable_mocktime()

    def log_title(self):
        title = "*** Starting %s ***" % self.__class__.__name__
        underline = "-" * len(title)
        description = "Tests the 'fake stake' scenarios.\n" \
                      "1) Stake on main chain with coinstake input spent on the same block\n" \
                      "2) Stake on main chain with coinstake input spent on a previous block\n" \
                      "3) Stake on a fork chain with coinstake input spent (later) in main chain\n"
        self.log.info("\n\n%s\n%s\n%s\n", title, underline, description)


    def run_test(self):
        # init custom fields
        self.mocktime -= (131 * 60)
        self.recipient_0 = self.nodes[0].getnewaddress()
        self.recipient_1 = self.nodes[1].getnewaddress()
        self.init_dummy_key()

        # start test
        self.log_title()
        set_node_times(self.nodes, self.mocktime)

        self.log.info("Extending the shared chain through height %d", self.FORK_HEIGHT)
        for _ in range(self.FORK_HEIGHT - 200):
            self.mocktime = self.generate_pos(0, self.mocktime)
        sync_blocks(self.nodes)

        # Check Tests 1-3
        self.test_1()
        self.test_2()
        self.test_3()


    # ** PoS block - cstake input spent on the same block
    def test_1(self):
        print()   # add blank line without log indent
        self.log.info("** Fake Stake - Test_1")

        assert_equal(self.nodes[1].getblockcount(), self.FORK_HEIGHT)
        self.utxos_to_spend = self.nodes[1].listunspent()
        assert_equal(len(self.utxos_to_spend), 50)
        self.log.info("50 'utxos_to_spend' collected.")

        self.log.info("Mining 5 blocks as fork depth...")
        for i in range(5):
            self.mocktime = self.generate_pos(0, self.mocktime)
        sync_blocks(self.nodes)

        assert_equal(self.nodes[1].getblockcount(), self.FORK_HEIGHT + 5)
        self.fake_stake(list(self.utxos_to_spend), fDoubleSpend=True)
        self.log.info("--> Test_1 passed")

    # ** PoS block - cstake input spent in the past
    def test_2(self):
        print()   # add blank line without log indent
        self.log.info("** Fake Stake - Test_2")

        assert_equal(self.nodes[1].getblockcount(), self.FORK_HEIGHT + 5)
        txid = self.spend_utxos(1, self.utxos_to_spend, self.recipient_0)[0]
        self.log.info("Broadcast spend of stake inputs: %s", txid)
        self.original_spend = txid
        self.sync_all()

        self.log.info("Mining 5 blocks to include the spends...")
        for i in range(5):
            self.mocktime = self.generate_pos(0, self.mocktime)
        sync_blocks(self.nodes)
        self.check_tx_in_chain(0, txid)
        assert_equal(self.nodes[1].getbalance(), 0)

        assert_equal(self.nodes[1].getblockcount(), self.FORK_HEIGHT + 10)
        self.fake_stake(list(self.utxos_to_spend))
        self.log.info("--> Test_2 passed")

    # ** PoS block - cstake input spent in the future
    def test_3(self):
        print()  # add blank line without log indent
        self.log.info("** Fake Stake - Test_3")

        node = self.nodes[1]
        assert_equal(node.getblockcount(), self.FORK_HEIGHT + 10)
        original_tip = node.getbestblockhash()
        original_work = int(node.getblockheader(original_tip)["chainwork"], 16)
        self.fake_stake(list(self.utxos_to_spend), nHeight=self.FORK_HEIGHT + 1)
        assert_equal(node.getblockcount(), self.FORK_HEIGHT + 2)
        assert_equal(node.getblockheader(original_tip)["confirmations"], -1)
        assert_greater_than(int(node.getblockheader(node.getbestblockhash())["chainwork"], 16),
                            original_work)
        # The transaction spending the fork's inputs was confirmed on the old branch.
        assert_equal(node.gettransaction(self.original_spend)["confirmations"] < 0, True)
        self.log.info("--> Test_3 passed")


    def fake_stake(self,
                   staking_utxo_list,
                   nHeight=-1,
                   fDoubleSpend=False):
        """ General method to create, send and test the spam blocks
        :param    staking_utxo_list:  (string list) utxos to use for staking
                  nHeight:            (int, optional) height of the staked block.
                                        Used only for fork chain. In main chain it's current height + 1
                  fDoubleSpend:       (bool) if true, stake input is double spent in block.vtx
        :return:
        """
        node = self.nodes[1]
        currHeight = node.getblockcount()
        isMainChain = (nHeight == -1)
        nTime = self.mocktime
        if isMainChain:
            nHeight = currHeight + 1
        prevBlockHash = self.nodes[1].getblockhash(nHeight - 1)
        prevModifier = node.getblock(prevBlockHash)["stakeModifier"]
        nTime += (nHeight - currHeight) * 60

        # New block hash, coinstake input and list of txes
        first_fork_hash = None
        stakedUtxo = None

        # For each test, send three blocks.
        # On main chain they are all the same height.
        # On fork chain, send three blocks where both the second and third block sent,
        # are built on top of the first one.
        for i in range(3):
            fMustBeAccepted = (not isMainChain and i != 1)
            block_txes = []

            # update block number and prevBlock hash on second block sent on forked chain
            if not isMainChain and i == 1:
                nHeight += 1
                nTime += 60
                prevBlockHash = first_fork_hash
                prevModifier = node.getblock(prevBlockHash)["stakeModifier"]

            stakeInputs = self.get_prevouts(1, staking_utxo_list, False, nHeight - 1)
            # Update stake inputs for second block sent on forked chain (must stake the same input)
            if not isMainChain and i == 1:
                stakeInputs = self.get_prevouts(1, [stakedUtxo], False, nHeight-1)

            # Make spam txes sending the inputs to DUMMY_KEY in order to test double spends
            if fDoubleSpend:
                spending_prevouts = self.get_prevouts(1, staking_utxo_list)
                block_txes = self.make_txes(1, spending_prevouts, self.DUMMY_KEY.get_pubkey())

            # Stake the spam block
            block = self.stake_block(1, nHeight, prevBlockHash, prevModifier, stakeInputs,
                                     nTime, "", block_txes, fDoubleSpend)
            # Log stake input
            prevout = COutPoint()
            prevout.deserialize_uniqueness(BytesIO(block.prevoutStake))
            self.log.info("Staked input: [%s...-%s]" % ('{:x}'.format(prevout.hash)[:12], prevout.n))

            # Try submitblock and check result
            self.log.info("Trying to send block [%s...] with height=%d" % (block.hash[:16], nHeight))
            tip_before = node.getbestblockhash()
            result = node.submitblock(bytes_to_hex_str(block.serialize()))
            if fMustBeAccepted:
                assert_equal(result, None)
                sync_blocks(self.nodes)
                for peer in self.nodes:
                    assert_equal(peer.getbestblockhash(), block.hash)
                    assert_equal(peer.getblockhash(nHeight), block.hash)
                    assert_equal(peer.getblockheader(block.hash)["previousblockhash"], prevBlockHash)
                if i == 0:
                    first_fork_hash = block.hash
            else:
                # submitblock can return null if the invalid block was rejected
                # before the block-checked callback. Check chain state separately.
                assert result in (None, "rejected"), result
                sync_blocks(self.nodes)
                for peer in self.nodes:
                    assert_equal(peer.getbestblockhash(), tip_before)
                try:
                    node.getblock(block.hash)
                except JSONRPCException as error:
                    assert error.error["message"] in ("Can't read block from disk", "Block not found")
                else:
                    raise AssertionError("Invalid block was stored: " + block.hash)

            # Update curr block data
            stakedUtxo = [x for x in staking_utxo_list if COutPoint(
                int(x['txid'], 16), x['vout']).serialize_uniqueness() == block.prevoutStake][0]

            # Remove the used coinstake input (except before second block on fork chain)
            if isMainChain or i != 0:
                staking_utxo_list.remove(stakedUtxo)

        self.log.info("All blocks sent")


if __name__ == '__main__':
    FakeStakeTest().main()
