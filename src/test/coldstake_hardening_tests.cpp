// Copyright (c) 2026 The DigiWage developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "chainparams.h"
#include "primitives/transaction.h"
#include "script/interpreter.h"
#include "script/script.h"
#include "script/standard.h"
#include "test/test_digiwage.h"

#include <limits>

#include <boost/test/unit_test.hpp>

BOOST_FIXTURE_TEST_SUITE(coldstake_hardening_tests, BasicTestingSetup)

static CScript ColdStakeScript(unsigned char staker, unsigned char owner)
{
    return CScript() << OP_DUP << OP_HASH160 << OP_ROT << OP_IF << OP_CHECKCOLDSTAKEVERIFY
                     << std::vector<unsigned char>(20, staker) << OP_ELSE << std::vector<unsigned char>(20, owner)
                     << OP_ENDIF << OP_EQUALVERIFY << OP_CHECKSIG;
}

static CTransaction Coinstake(int ins, const std::vector<CTxOut>& outs)
{
    CMutableTransaction tx;
    for (int i = 0; i < ins; i++)
        tx.vin.push_back(CTxIn(uint256S("01"), i, CScript() << OP_1));
    tx.vout.push_back(CTxOut(0, CScript()));
    for (const CTxOut& o : outs) tx.vout.push_back(o);
    return CTransaction(tx);
}

BOOST_AUTO_TEST_CASE(coldstake_interior_output_theft)
{
    const CScript owner = ColdStakeScript(0x11, 0x22);
    BOOST_CHECK(owner.IsPayToColdStaking());
    const CScript attacker = CScript() << OP_DUP << OP_HASH160 << std::vector<unsigned char>(20, 0x33) << OP_EQUALVERIFY << OP_CHECKSIG;

    std::vector<CTxOut> theft;
    theft.push_back(CTxOut(1 * COIN, owner));
    theft.push_back(CTxOut(9999 * COIN, attacker));
    theft.push_back(CTxOut(3 * COIN, attacker));
    const CTransaction t1 = Coinstake(1, theft);
    BOOST_CHECK(t1.IsCoinStake());
    // Legacy rule: the interior loop only ran with more than three inputs.
    BOOST_CHECK(t1.CheckColdStake(owner, false));
    // Stake hardening rejects it.
    BOOST_CHECK(!t1.CheckColdStake(owner, true));
    BOOST_CHECK(!Coinstake(4, theft).CheckColdStake(owner, false));

    std::vector<CTxOut> honest;
    honest.push_back(CTxOut(5000 * COIN, owner));
    honest.push_back(CTxOut(5005 * COIN, owner));
    honest.push_back(CTxOut(3 * COIN, attacker)); // masternode payment
    BOOST_CHECK(Coinstake(1, honest).CheckColdStake(owner, false));
    BOOST_CHECK(Coinstake(1, honest).CheckColdStake(owner, true));
}

BOOST_AUTO_TEST_CASE(coldstake_strict_is_not_a_standard_flag)
{
    // CheckProofOfStake verifies stake inputs with STANDARD_SCRIPT_VERIFY_FLAGS
    // in consensus; the strict rule must only come in by height.
    BOOST_CHECK(!(STANDARD_SCRIPT_VERIFY_FLAGS & SCRIPT_VERIFY_COLDSTAKE_STRICT));
    BOOST_CHECK(!(MANDATORY_SCRIPT_VERIFY_FLAGS & SCRIPT_VERIFY_COLDSTAKE_STRICT));
}

BOOST_AUTO_TEST_CASE(hardening_unset_on_live_networks)
{
    // Until a release height is chosen, mainnet and testnet never apply the
    // new rules, so existing history is never re-validated differently.
    SelectParams(CBaseChainParams::MAIN);
    BOOST_CHECK_EQUAL(Params().GetConsensus().height_start_StakeHardening, std::numeric_limits<int>::max());
    SelectParams(CBaseChainParams::TESTNET);
    BOOST_CHECK_EQUAL(Params().GetConsensus().height_start_StakeHardening, std::numeric_limits<int>::max());
    SelectParams(CBaseChainParams::MAIN); // restore the fixture default
}

BOOST_AUTO_TEST_SUITE_END()
