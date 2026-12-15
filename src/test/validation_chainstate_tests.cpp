// Copyright (c) 2020-2022 The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.
//
#include <chainparams.h>
#include <consensus/validation.h>
#include <node/miner.h>
#include <pow.h>
#include <version.h>
#include <streams.h>
#include <util/strencodings.h>
#include <cstdlib>
#include <cstdio>
#include <random.h>
#include <rpc/blockchain.h>
#include <sync.h>
#include <test/util/chainstate.h>
#include <test/util/coins.h>
#include <test/util/random.h>
#include <test/util/setup_common.h>
#include <uint256.h>
#include <validation.h>

#include <vector>

#include <boost/test/unit_test.hpp>

BOOST_FIXTURE_TEST_SUITE(validation_chainstate_tests, ChainTestingSetup)

//! Test resizing coins-related Chainstate caches during runtime.
//!
BOOST_AUTO_TEST_CASE(validation_chainstate_resize_caches)
{
    ChainstateManager& manager = *Assert(m_node.chainman);
    CTxMemPool& mempool = *Assert(m_node.mempool);
    Chainstate& c1 = WITH_LOCK(cs_main, return manager.InitializeChainstate(&mempool));
    c1.InitCoinsDB(
        /*cache_size_bytes=*/1 << 23, /*in_memory=*/true, /*should_wipe=*/false);
    WITH_LOCK(::cs_main, c1.InitCoinsCache(1 << 23));
    BOOST_REQUIRE(c1.LoadGenesisBlock()); // Need at least one block loaded to be able to flush caches

    // Add a coin to the in-memory cache, upsize once, then downsize.
    {
        LOCK(::cs_main);
        const auto outpoint = AddTestCoin(c1.CoinsTip());

        // Set a meaningless bestblock value in the coinsview cache - otherwise we won't
        // flush during ResizecoinsCaches() and will subsequently hit an assertion.
        c1.CoinsTip().SetBestBlock(InsecureRand256());

        BOOST_CHECK(c1.CoinsTip().HaveCoinInCache(outpoint));

        c1.ResizeCoinsCaches(
            1 << 24,  // upsizing the coinsview cache
            1 << 22  // downsizing the coinsdb cache
        );

        // View should still have the coin cached, since we haven't destructed the cache on upsize.
        BOOST_CHECK(c1.CoinsTip().HaveCoinInCache(outpoint));

        c1.ResizeCoinsCaches(
            1 << 22,  // downsizing the coinsview cache
            1 << 23  // upsizing the coinsdb cache
        );

        // The view cache should be empty since we had to destruct to downsize.
        BOOST_CHECK(!c1.CoinsTip().HaveCoinInCache(outpoint));
    }
}

//! Test UpdateTip behavior for both active and background chainstates.
//!
//! When run on the background chainstate, UpdateTip should do a subset
//! of what it does for the active chainstate.
BOOST_FIXTURE_TEST_CASE(chainstate_update_tip, TestChain100Setup)
{
    ChainstateManager& chainman = *Assert(m_node.chainman);
    uint256 curr_tip = ::g_best_block;

    // Mine 10 more blocks, putting at us height 110 where a valid assumeutxo value can
    // be found.
    mineBlocks(10);

    // After adding some blocks to the tip, best block should have changed.
    BOOST_CHECK(::g_best_block != curr_tip);

    BOOST_REQUIRE(CreateAndActivateUTXOSnapshot(
        this, NoMalleation, /*reset_chainstate=*/ true));

    // Ensure our active chain is the snapshot chainstate.
    BOOST_CHECK(WITH_LOCK(::cs_main, return chainman.IsSnapshotActive()));

    curr_tip = ::g_best_block;

    // Mine a new block on top of the activated snapshot chainstate.
    mineBlocks(1);  // Defined in TestChain100Setup.

    // After adding some blocks to the snapshot tip, best block should have changed.
    BOOST_CHECK(::g_best_block != curr_tip);

    curr_tip = ::g_best_block;

    BOOST_CHECK_EQUAL(chainman.GetAll().size(), 2);

    Chainstate& background_cs{*[&] {
        for (Chainstate* cs : chainman.GetAll()) {
            if (cs != &chainman.ActiveChainstate()) {
                return cs;
            }
        }
        assert(false);
    }()};

    // Create a block to append to the validation chain.
    std::vector<CMutableTransaction> noTxns;
    CScript scriptPubKey = CScript() << ToByteVector(coinbaseKey.GetPubKey()) << OP_CHECKSIG;
    CBlock validation_block = this->CreateBlock(noTxns, scriptPubKey, background_cs);
    auto pblock = std::make_shared<const CBlock>(validation_block);
    BlockValidationState state;
    CBlockIndex* pindex = nullptr;
    const CChainParams& chainparams = Params();
    bool newblock = false;

    // TODO: much of this is inlined from ProcessNewBlock(); just reuse PNB()
    // once it is changed to support multiple chainstates.
    {
        LOCK(::cs_main);
        bool checked = CheckBlock(*pblock, state, chainparams.GetConsensus(), chainman.ActiveChainstate());
        BOOST_CHECK(checked);
        bool accepted = background_cs.AcceptBlock(
            pblock, state, &pindex, true, nullptr, &newblock, true);
        BOOST_CHECK(accepted);
    }
    // UpdateTip is called here
    bool block_added = background_cs.ActivateBestChain(state, pblock);

    // Ensure tip is as expected
    BOOST_CHECK_EQUAL(background_cs.m_chain.Tip()->GetBlockHash(), validation_block.GetHash());

    // g_best_block should be unchanged after adding a block to the background
    // validation chain.
    BOOST_CHECK(block_added);
    BOOST_CHECK_EQUAL(curr_tip, ::g_best_block);
}

// R10F diagnostic only: export the deterministic unit-test UTXO set without
// modifying the pinned AssumeUTXO hashes or activating an unverified snapshot.
BOOST_FIXTURE_TEST_CASE(r10f_snapshot_and_mining_reference, TestChain100Setup)
{
    const char* output = std::getenv("DIGIWAGE_R10F_REFERENCE_DIR");
    // The complete suite can run without exporting private reference files.
    const bool export_reference = output != nullptr;
    const fs::path root = export_reference ? fs::u8path(output) : fs::path{};
    ChainstateManager& chainman = *Assert(m_node.chainman);
    BOOST_REQUIRE_EQUAL(WITH_LOCK(cs_main, return chainman.ActiveHeight()), 2000);
    for (const int height : {2010, 2100}) {
        const int current = WITH_LOCK(cs_main, return chainman.ActiveHeight());
        mineBlocks(height - current);
        BOOST_REQUIRE_EQUAL(WITH_LOCK(cs_main, return chainman.ActiveHeight()), height);
        BOOST_REQUIRE_EQUAL(m_coinbase_txns.size(), static_cast<size_t>(height));
        if (!export_reference) continue;
        const fs::path path = root / fs::u8path("snapshot-" + std::to_string(height) + ".dat");
        AutoFile outfile{fsbridge::fopen(path, "wb")};
        BOOST_REQUIRE(!outfile.IsNull());
        const UniValue result = CreateUTXOSnapshot(m_node, chainman.ActiveChainstate(), outfile, path, path);
        BOOST_TEST_MESSAGE("R10F_SNAPSHOT " << height << " " << result.write());
        outfile.fclose();
        const fs::path tx_path = root / fs::u8path("coinbases-" + std::to_string(height) + ".tsv");
        AutoFile txfile{fsbridge::fopen(tx_path, "wb")};
        BOOST_REQUIRE(!txfile.IsNull());
        for (size_t i = 0; i < m_coinbase_txns.size(); ++i) {
            const auto& tx = m_coinbase_txns[i];
            CDataStream raw(SER_NETWORK, PROTOCOL_VERSION | SERIALIZE_TRANSACTION_NO_WITNESS);
            raw << *tx;
            const std::string hex = HexStr(Span<const std::byte>{raw.data(), raw.size()});
            BOOST_REQUIRE(std::fprintf(txfile.Get(), "%zu\t%s\t%s\n", i + 1, tx->GetHash().GetHex().c_str(), hex.c_str()) > 0);
        }
        BOOST_REQUIRE_EQUAL(txfile.fclose(), 0);
    }
    // Verify a mature, accepted coinbase can fund a real transaction and be
    // selected by the existing assembler. This is not the old miner suite.
    const auto& first = m_coinbase_txns.front();
    const CScript dest = CScript() << ToByteVector(coinbaseKey.GetPubKey()) << OP_CHECKSIG;
    const CAmount fee = 1000000;
    BOOST_REQUIRE(first->vout[0].nValue > fee);
    auto spend = CreateValidMempoolTransaction(first, 0, 1, coinbaseKey, dest,
                                               first->vout[0].nValue - fee, false);
    {
        LOCK(cs_main);
        const auto result = chainman.ProcessTransaction(MakeTransactionRef(spend));
        BOOST_REQUIRE(result.m_result_type == MempoolAcceptResult::ResultType::VALID);
    }
    auto tmpl = node::BlockAssembler{chainman.ActiveChainstate(), m_node.mempool.get()}.CreateNewBlock(dest);
    BOOST_REQUIRE(tmpl);
    CBlock& block = tmpl->block;
    BOOST_REQUIRE_EQUAL(block.vtx.size(), 2U);
    BOOST_CHECK_EQUAL(block.vtx[1]->GetHash(), spend.GetHash());
    BOOST_REQUIRE(GetWitnessCommitmentIndex(block) != NO_WITNESS_COMMITMENT);
    node::RegenerateCommitments(block, chainman);
    unsigned int attempts = 0;
    while (!CheckProofOfWork(block.GetHash(), block.nBits, chainman.GetConsensus()) && attempts < 1000000) {
        ++block.nNonce;
        ++attempts;
    }
    BOOST_REQUIRE(CheckProofOfWork(block.GetHash(), block.nBits, chainman.GetConsensus()));
    BOOST_REQUIRE(chainman.ProcessNewBlock(std::make_shared<const CBlock>(block), true, true, nullptr));
    BOOST_CHECK_EQUAL(WITH_LOCK(cs_main, return chainman.ActiveHeight()), 2101);
    BOOST_TEST_MESSAGE("R10F_DYNAMIC_MINING_REFERENCE_PASS");
}

BOOST_AUTO_TEST_SUITE_END()
