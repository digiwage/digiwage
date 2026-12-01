// Copyright (c) 2014-2021 The Bitcoin Core developers
// Copyright (c) 2026 The DigiWage developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <chainparams.h>
#include <consensus/amount.h>
#include <net.h>
#include <signet.h>
#include <uint256.h>
#include <validation.h>

#include <test/util/setup_common.h>

#include <boost/test/unit_test.hpp>

BOOST_FIXTURE_TEST_SUITE(validation_tests, TestingSetup)

static void TestBlockSubsidyHalvings(const Consensus::Params& consensusParams)
{
    int maxHalvings = 7;

    if (consensusParams.digiwage_history) {
        // DigiWage keeps the PIVX-era emission: the halving divides whichever
        // GetBlockValue tier applies, starting at digiwage_halving_start_height
        // (the contract fork, far past the last tier, so the frozen 7.5 COIN
        // tier is what halves). Qtum's 4-COIN initial subsidy never applies.
        const int start = consensusParams.digiwage_halving_start_height;
        CAmount nFirst = GetBlockSubsidy(start, consensusParams);
        CAmount nPrev = nFirst * 2;
        for (int nHalvings = 0; nHalvings < maxHalvings; nHalvings++) {
            int nHeight = start + nHalvings * consensusParams.nSubsidyHalvingInterval;
            CAmount nSubsidy = GetBlockSubsidy(nHeight, consensusParams);
            BOOST_CHECK(nSubsidy <= nFirst);
            BOOST_CHECK_EQUAL(nSubsidy, nPrev / 2);
            nPrev = nSubsidy;
        }
        BOOST_CHECK_EQUAL(GetBlockSubsidy(start + maxHalvings * consensusParams.nSubsidyHalvingInterval, consensusParams), 0);
        return;
    }

    CAmount nInitialSubsidy = 4 * COIN;

    CAmount nPreviousSubsidy = nInitialSubsidy * 2; // for height == LastPoWBlock + 1
    BOOST_CHECK_EQUAL(nPreviousSubsidy, nInitialSubsidy * 2);
    for (int nHalvings = 0; nHalvings < maxHalvings; nHalvings++) {
        int nHeight = nHalvings * consensusParams.nSubsidyHalvingInterval + consensusParams.nLastBigReward + 1;
        CAmount nSubsidy = GetBlockSubsidy(nHeight, consensusParams);
        BOOST_CHECK(nSubsidy <= nInitialSubsidy);
        BOOST_CHECK_EQUAL(nSubsidy, nPreviousSubsidy / 2);
        nPreviousSubsidy = nSubsidy;
    }
    BOOST_CHECK_EQUAL(GetBlockSubsidy(maxHalvings * consensusParams.nSubsidyHalvingInterval + consensusParams.nLastBigReward + 1, consensusParams), 0);
}

static void TestBlockSubsidyHalvings(int nSubsidyHalvingInterval)
{
    Consensus::Params consensusParams;
    consensusParams.digiwage_history = false; // exercise the Qtum emission path
    consensusParams.nSubsidyHalvingInterval = nSubsidyHalvingInterval;
    consensusParams.nReduceBlocktimeHeight = 0x7fffffff;
    TestBlockSubsidyHalvings(consensusParams);
}

BOOST_AUTO_TEST_CASE(block_subsidy_test)
{
    const auto chainParams = CreateChainParams(*m_node.args, CBaseChainParams::MAIN);
    Consensus::Params consensusParams = chainParams->GetConsensus();
    consensusParams.nReduceBlocktimeHeight = 0x7fffffff; // Check for the halving before fork for target spacing
    TestBlockSubsidyHalvings(consensusParams); // As in main
    TestBlockSubsidyHalvings(150); // As in regtest
    TestBlockSubsidyHalvings(1000); // Just another interval
}

BOOST_AUTO_TEST_CASE(subsidy_limit_test)
{
    const auto chainParams = CreateChainParams(*m_node.args, CBaseChainParams::MAIN);
    const Consensus::Params& consensusParams = chainParams->GetConsensus();

    // DigiWage mainnet keeps the PIVX-era emission (digiwage_history): a fixed
    // premine in block 1, then flat GetBlockValue tiers, with the halving only
    // engaging at digiwage_halving_start_height (the contract fork). The stock
    // Qtum "4 COIN >> halvings" curve never runs on this chain, so this test
    // mirrors GetBlockSubsidy's digiwage_history branch and checks the code
    // against it at every height, together with the whole-chain invariants.
    BOOST_REQUIRE(consensusParams.digiwage_history);

    auto expected = [&](int nHeight) -> CAmount {
        if (nHeight == 0) return 120 * COIN;       // serialized genesis output
        if (nHeight == 1) return 27179800 * COIN;  // premine
        CAmount nSubsidy;
        if (nHeight <= 86400) nSubsidy = 120 * COIN;
        else if (nHeight <= 259200) nSubsidy = 60 * COIN;
        else if (nHeight <= 432000) nSubsidy = 30 * COIN;
        else if (nHeight <= 604800) nSubsidy = 15 * COIN;
        else nSubsidy = 75 * COIN / 10;            // 7.5 COIN
        if (nHeight >= consensusParams.digiwage_halving_start_height) {
            int halvings = (nHeight - consensusParams.digiwage_halving_start_height)
                            / consensusParams.nSubsidyHalvingInterval;
            if (halvings >= 7) return 0;
            nSubsidy >>= halvings;
        }
        return nSubsidy;
    };

    // Seven halvings past the start height the reward is exhausted; iterate a
    // little beyond that so genesis, the premine, every tier boundary, the
    // halving ramp and the zero cap are all exercised.
    const int zeroAt = consensusParams.digiwage_halving_start_height
                       + 7 * consensusParams.nSubsidyHalvingInterval;
    const int nMaxHeight = zeroAt + 10;
    CAmount nSum = 0;
    for (int nHeight = 0; nHeight < nMaxHeight; nHeight++) {
        CAmount nSubsidy = GetBlockSubsidy(nHeight, consensusParams);
        BOOST_CHECK_EQUAL(nSubsidy, expected(nHeight));
        nSum += nSubsidy;
        BOOST_CHECK(MoneyRange(nSum));
    }
    // Emission stays exhausted once seven halvings have elapsed.
    BOOST_CHECK_EQUAL(GetBlockSubsidy(zeroAt, consensusParams), 0);
    BOOST_CHECK_EQUAL(GetBlockSubsidy(zeroAt + 1000000, consensusParams), 0);
    // The whole supply is positive and within the money range.
    BOOST_CHECK(nSum > 0);
    BOOST_CHECK(MoneyRange(nSum));
}

BOOST_AUTO_TEST_CASE(signet_parse_tests)
{
    ArgsManager signet_argsman;
    signet_argsman.ForceSetArg("-signetchallenge", "51"); // set challenge to OP_TRUE
    const auto signet_params = CreateChainParams(signet_argsman, CBaseChainParams::SIGNET);
    CBlock block;
    BOOST_CHECK(signet_params->GetConsensus().signet_challenge == std::vector<uint8_t>{OP_TRUE});
    CScript challenge{OP_TRUE};

    // empty block is invalid
    BOOST_CHECK(!SignetTxs::Create(block, challenge));
    BOOST_CHECK(!CheckSignetBlockSolution(block, signet_params->GetConsensus()));

    // no witness commitment
    CMutableTransaction cb;
    cb.vout.emplace_back(0, CScript{});
    block.vtx.push_back(MakeTransactionRef(cb));
    block.vtx.push_back(MakeTransactionRef(cb)); // Add dummy tx to exercise merkle root code
    BOOST_CHECK(!SignetTxs::Create(block, challenge));
    BOOST_CHECK(!CheckSignetBlockSolution(block, signet_params->GetConsensus()));

    // no header is treated valid
    std::vector<uint8_t> witness_commitment_section_141{0xaa, 0x21, 0xa9, 0xed};
    for (int i = 0; i < 32; ++i) {
        witness_commitment_section_141.push_back(0xff);
    }
    cb.vout.at(0).scriptPubKey = CScript{} << OP_RETURN << witness_commitment_section_141;
    block.vtx.at(0) = MakeTransactionRef(cb);
    BOOST_CHECK(SignetTxs::Create(block, challenge));
    BOOST_CHECK(CheckSignetBlockSolution(block, signet_params->GetConsensus()));

    // no data after header, valid
    std::vector<uint8_t> witness_commitment_section_325{0xec, 0xc7, 0xda, 0xa2};
    cb.vout.at(0).scriptPubKey = CScript{} << OP_RETURN << witness_commitment_section_141 << witness_commitment_section_325;
    block.vtx.at(0) = MakeTransactionRef(cb);
    BOOST_CHECK(SignetTxs::Create(block, challenge));
    BOOST_CHECK(CheckSignetBlockSolution(block, signet_params->GetConsensus()));

    // Premature end of data, invalid
    witness_commitment_section_325.push_back(0x01);
    witness_commitment_section_325.push_back(0x51);
    cb.vout.at(0).scriptPubKey = CScript{} << OP_RETURN << witness_commitment_section_141 << witness_commitment_section_325;
    block.vtx.at(0) = MakeTransactionRef(cb);
    BOOST_CHECK(!SignetTxs::Create(block, challenge));
    BOOST_CHECK(!CheckSignetBlockSolution(block, signet_params->GetConsensus()));

    // has data, valid
    witness_commitment_section_325.push_back(0x00);
    cb.vout.at(0).scriptPubKey = CScript{} << OP_RETURN << witness_commitment_section_141 << witness_commitment_section_325;
    block.vtx.at(0) = MakeTransactionRef(cb);
    BOOST_CHECK(SignetTxs::Create(block, challenge));
    BOOST_CHECK(CheckSignetBlockSolution(block, signet_params->GetConsensus()));

    // Extraneous data, invalid
    witness_commitment_section_325.push_back(0x00);
    cb.vout.at(0).scriptPubKey = CScript{} << OP_RETURN << witness_commitment_section_141 << witness_commitment_section_325;
    block.vtx.at(0) = MakeTransactionRef(cb);
    BOOST_CHECK(!SignetTxs::Create(block, challenge));
    BOOST_CHECK(!CheckSignetBlockSolution(block, signet_params->GetConsensus()));
}

//! Test retrieval of valid assumeutxo values.
BOOST_AUTO_TEST_CASE(test_assumeutxo)
{
    const auto params = CreateChainParams(*m_node.args, CBaseChainParams::UNITTEST);

    // These heights don't have assumeutxo configurations associated, per the contents
    // of kernel/chainparams.cpp.
    std::vector<int> bad_heights{0, 2000, 2011, 2015, 2109, 2111};

    for (auto empty : bad_heights) {
        const auto out = ExpectedAssumeutxo(empty, *params);
        BOOST_CHECK(!out);
    }

    const auto out110 = *ExpectedAssumeutxo(2010, *params);
    BOOST_CHECK_EQUAL(out110.hash_serialized.ToString(), "f3ad83776715ee9b09a7a43421b6fe17701fb2247370a4ea9fcf0b073639cac9");
    BOOST_CHECK_EQUAL(out110.nChainTx, 2010U);

    const auto out210 = *ExpectedAssumeutxo(2100, *params);
    BOOST_CHECK_EQUAL(out210.hash_serialized.ToString(), "677f8902ca481677862d19fbe8c6214f596c8b475aabfe4273361485fc4e6fb4");
    BOOST_CHECK_EQUAL(out210.nChainTx, 2100U);
}

BOOST_AUTO_TEST_SUITE_END()
