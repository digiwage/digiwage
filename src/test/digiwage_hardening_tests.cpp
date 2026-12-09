// Copyright (c) 2026 The DigiWage developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <chainparams.h>
#include <consensus/amount.h>
#include <kernel/chainparams.h>
#include <policy/policy.h>
#include <primitives/transaction.h>
#include <script/interpreter.h>
#include <script/script.h>
#include <test/util/setup_common.h>
#include <validation.h>
#include <uint256.h>

#include <boost/test/unit_test.hpp>

#include <cstring>
#include <limits>

BOOST_FIXTURE_TEST_SUITE(digiwage_hardening_tests, BasicTestingSetup)

namespace {
CScript ColdStakeScript(unsigned char staker, unsigned char owner)
{
    return CScript{} << OP_DUP << OP_HASH160 << OP_ROT << OP_IF
                     << OP_CHECKCOLDSTAKEVERIFY << std::vector<unsigned char>(20, staker) << OP_ELSE
                     << std::vector<unsigned char>(20, owner) << OP_ENDIF
                     << OP_EQUALVERIFY << OP_CHECKSIG;
}

// A coinstake spending `ins` cold-stake inputs (identical scriptSigs) with the
// given outputs after the empty marker.
CMutableTransaction ColdStakeCoinstake(int ins, const std::vector<CTxOut>& outs)
{
    CMutableTransaction tx;
    for (int i = 0; i < ins; ++i) {
        tx.vin.emplace_back(COutPoint{uint256::ONE, (uint32_t)i}, CScript{} << OP_1);
    }
    tx.vout.emplace_back(0, CScript{}); // coinstake marker
    for (const auto& o : outs) tx.vout.push_back(o);
    return tx;
}

bool Check(const CMutableTransaction& tx, const CScript& script, bool strict)
{
    MutableTransactionSignatureChecker checker(&tx, 0, 0, MissingDataBehavior::FAIL);
    return checker.CheckColdStake(script, strict);
}
} // namespace

BOOST_AUTO_TEST_CASE(coldstake_interior_output_theft)
{
    const CScript owner = ColdStakeScript(0x11, 0x22);
    const CScript attacker = CScript{} << OP_DUP << OP_HASH160 << std::vector<unsigned char>(20, 0x33) << OP_EQUALVERIFY << OP_CHECKSIG;

    // The audit's theft shape: [marker, P2CS 1 COIN, attacker (principal), trailing payee].
    const auto theft = ColdStakeCoinstake(1, {{1 * COIN, owner}, {9999 * COIN, attacker}, {3 * COIN, attacker}});
    // Legacy rule (below the hardening height): the interior loop only ran
    // with more than three inputs, so the theft passes -- the bug, kept for
    // history parity with v2.
    BOOST_CHECK(Check(theft, owner, /*strict=*/false));
    // Stake hardening: rejected.
    BOOST_CHECK(!Check(theft, owner, /*strict=*/true));
    // With four inputs the legacy rule did run the loop.
    BOOST_CHECK(!Check(ColdStakeCoinstake(4, {{1 * COIN, owner}, {9999 * COIN, attacker}, {3 * COIN, attacker}}), owner, false));

    // An honest cold stake (split outputs to the owner plus a trailing
    // masternode payment) passes both rules.
    const auto honest = ColdStakeCoinstake(1, {{5000 * COIN, owner}, {5005 * COIN, owner}, {3 * COIN, attacker}});
    BOOST_CHECK(Check(honest, owner, false));
    BOOST_CHECK(Check(honest, owner, true));
    // vout[1] must always pay the owner.
    BOOST_CHECK(!Check(ColdStakeCoinstake(1, {{10000 * COIN, attacker}}), owner, false));
    // The trailing output is free in the script rule; ConnectBlock's
    // CheckColdStakePrincipal bounds it by value (covered by the parity-net
    // live test, which runs a staker that tries exactly this).
    BOOST_CHECK(Check(ColdStakeCoinstake(1, {{1 * COIN, owner}, {9999 * COIN, attacker}}), owner, true));
    // Inputs with different scriptSigs are never a valid cold stake.
    auto mixed = honest;
    mixed.vin.emplace_back(COutPoint{uint256::ONE, 9}, CScript{} << OP_2);
    BOOST_CHECK(!Check(mixed, owner, true));
}

BOOST_AUTO_TEST_CASE(coldstake_strict_flag_only_by_height)
{
    // Wallet signing verifies against the standard flags, so a v3 wallet never
    // produces a coinstake the hardened consensus rule would reject.
    // Never a policy flag: the strict rule only comes in by height, through
    // the block script flags and the legacy stake-input flags.
    BOOST_CHECK(!(STANDARD_SCRIPT_VERIFY_FLAGS & SCRIPT_VERIFY_COLDSTAKE_STRICT));
    BOOST_CHECK(!(MANDATORY_SCRIPT_VERIFY_FLAGS & SCRIPT_VERIFY_COLDSTAKE_STRICT));
    Consensus::Params p{};
    p.BIP65Height = 350;
    p.digiwage_stake_hardening_height = 1000;
    // exactly v2's ConnectBlock flags: no WITNESS/TAPROOT, always DERSIG,
    // CLTV from the block after BIP65Height
    BOOST_CHECK_EQUAL(DigiwageLegacyBlockScriptFlags(350, p), (unsigned)(SCRIPT_VERIFY_P2SH | SCRIPT_VERIFY_DERSIG));
    BOOST_CHECK_EQUAL(DigiwageLegacyBlockScriptFlags(351, p), (unsigned)(SCRIPT_VERIFY_P2SH | SCRIPT_VERIFY_DERSIG | SCRIPT_VERIFY_CHECKLOCKTIMEVERIFY));
    BOOST_CHECK(DigiwageLegacyBlockScriptFlags(1000, p) & SCRIPT_VERIFY_COLDSTAKE_STRICT);
    BOOST_CHECK(!(DigiwageLegacyBlockScriptFlags(999, p) & SCRIPT_VERIFY_COLDSTAKE_STRICT));
    BOOST_CHECK(!(DigiwageLegacyStakeScriptFlags(999, p) & SCRIPT_VERIFY_COLDSTAKE_STRICT));
    BOOST_CHECK(DigiwageLegacyStakeScriptFlags(1000, p) & SCRIPT_VERIFY_COLDSTAKE_STRICT);
}

BOOST_AUTO_TEST_CASE(production_activation_identity_and_boundary)
{
    const auto main = CChainParams::Main();
    const auto test = CChainParams::TestNet();
    const auto check = [](const Consensus::Params& c, int expected_height) {
        BOOST_CHECK_EQUAL(c.digiwage_contract_height, expected_height);
        BOOST_CHECK_EQUAL(c.digiwage_halving_start_height, expected_height);
        BOOST_CHECK_EQUAL(c.digiwage_stake_hardening_height, expected_height);
        BOOST_CHECK_EQUAL(c.CSVHeight, expected_height);
        BOOST_CHECK_EQUAL(c.SegwitHeight, expected_height);
        BOOST_CHECK_EQUAL(c.QIP5Height, expected_height);
        BOOST_CHECK_EQUAL(c.QIP6Height, expected_height);
        BOOST_CHECK_EQUAL(c.QIP7Height, expected_height);
        BOOST_CHECK_EQUAL(c.nMuirGlacierHeight, expected_height);
        BOOST_CHECK_EQUAL(c.nLondonHeight, expected_height);
        BOOST_CHECK_EQUAL(c.nShanghaiHeight, expected_height);
        BOOST_CHECK_EQUAL(c.nEnableHeaderSignatureHeight, expected_height);
        BOOST_CHECK_EQUAL(c.nOfflineStakeHeight, std::numeric_limits<int>::max());
        for (int delta : {-2, -1, 0, 1, 2}) {
            const int h = expected_height + delta;
            const unsigned int contract_flags = GetContractScriptFlags(h, c);
            if (delta < 0) {
                BOOST_CHECK_EQUAL(contract_flags, 0U);
            } else {
                BOOST_CHECK(contract_flags & SCRIPT_EXEC_BYTE_CODE);
                BOOST_CHECK(contract_flags & SCRIPT_OUTPUT_SENDER);
            }
            BOOST_CHECK_EQUAL(bool(DigiwageLegacyStakeScriptFlags(h, c) & SCRIPT_VERIFY_COLDSTAKE_STRICT), delta >= 0);
            BOOST_CHECK_EQUAL(bool(DigiwageLegacyBlockScriptFlags(h, c) & SCRIPT_VERIFY_COLDSTAKE_STRICT), delta >= 0);
        }
    };
    check(main->GetConsensus(), 3580000);
    check(test->GetConsensus(), 1000);
    BOOST_CHECK(main->GetConsensus().hashGenesisBlock == uint256S("000009f854e700ab62642c7d3e94be65a1d8c112384f5edfb4b2b3fa3fecaef6"));
    BOOST_CHECK(test->GetConsensus().hashGenesisBlock == uint256S("000009c2139d4224dcf7e8c8bfd4199a6ab46f29645587d718a19c1bde7e76fc"));
    BOOST_CHECK_EQUAL(GetBlockSubsidy(4565499, main->GetConsensus()), 75 * COIN / 10);
    BOOST_CHECK_EQUAL(GetBlockSubsidy(4565500, main->GetConsensus()), 375 * COIN / 100);
}

BOOST_AUTO_TEST_CASE(mainnet_fork_parameters)
{
    const auto main = CChainParams::Main();
    const Consensus::Params& c = main->GetConsensus();
    // Offline staking stays off at the contract fork (decision 2026-11-28).
    BOOST_CHECK_EQUAL(c.nOfflineStakeHeight, std::numeric_limits<int>::max());
    // Stake hardening is active at the latest from the fork.
    BOOST_CHECK(c.digiwage_stake_hardening_height <= c.digiwage_contract_height);
    // SegWit/Taproot (Ordinals-capable) with the contract fork.
    BOOST_CHECK_EQUAL(c.SegwitHeight, c.digiwage_contract_height);
    // Header signatures and the EVM forks at the contract height.
    BOOST_CHECK_EQUAL(c.nEnableHeaderSignatureHeight, c.digiwage_contract_height);
    BOOST_CHECK_EQUAL(c.nShanghaiHeight, c.digiwage_contract_height);
    // Halving: from the fork, every 985500 blocks (~1.9 years at 60 s).
    BOOST_CHECK_EQUAL(c.digiwage_halving_start_height, c.digiwage_contract_height);
    BOOST_CHECK_EQUAL(c.nSubsidyHalvingInterval, 985500);
    const int f = c.digiwage_contract_height;
    BOOST_CHECK_EQUAL(GetBlockSubsidy(f - 1, c), 75 * COIN / 10);
    BOOST_CHECK_EQUAL(GetBlockSubsidy(f, c), 75 * COIN / 10);
    BOOST_CHECK_EQUAL(GetBlockSubsidy(f + 985500 - 1, c), 75 * COIN / 10);
    BOOST_CHECK_EQUAL(GetBlockSubsidy(f + 985500, c), 375 * COIN / 100);
    BOOST_CHECK_EQUAL(GetBlockSubsidy(f + 6 * 985500, c), 11718750);
    BOOST_CHECK_EQUAL(GetBlockSubsidy(f + 7 * 985500, c), 0);
}

BOOST_AUTO_TEST_CASE(testnet_follows_mainnet_from_its_fork)
{
    const auto test = CChainParams::TestNet();
    const Consensus::Params& c = test->GetConsensus();
    const int f = c.digiwage_contract_height;
    BOOST_CHECK_EQUAL(f, 1000);
    // Every v3 rule activates with the fork, as on mainnet.
    BOOST_CHECK_EQUAL(c.SegwitHeight, f);
    BOOST_CHECK_EQUAL(c.CSVHeight, f);
    BOOST_CHECK_EQUAL(c.digiwage_stake_hardening_height, f);
    BOOST_CHECK_EQUAL(c.nEnableHeaderSignatureHeight, f);
    BOOST_CHECK_EQUAL(c.QIP5Height, f);
    BOOST_CHECK_EQUAL(c.nShanghaiHeight, f);
    BOOST_CHECK_EQUAL(c.nOfflineStakeHeight, std::numeric_limits<int>::max());
    BOOST_CHECK_EQUAL(c.podMessageMagic, POD_MESSAGE_MAGIC);
    BOOST_CHECK(c.digiwage_cold_staking_allowed);

    // One halving 180 blocks after the fork, then mainnet's interval.
    BOOST_CHECK_EQUAL(c.digiwage_halving_start_height, f);
    BOOST_CHECK_EQUAL(c.digiwage_first_halving_interval, 180);
    BOOST_CHECK_EQUAL(c.nSubsidyHalvingInterval, 985500);
    BOOST_CHECK_EQUAL(GetBlockSubsidy(f - 1, c), 120 * COIN);
    BOOST_CHECK_EQUAL(GetBlockSubsidy(f, c), 120 * COIN);
    BOOST_CHECK_EQUAL(GetBlockSubsidy(f + 179, c), 120 * COIN);
    BOOST_CHECK_EQUAL(GetBlockSubsidy(f + 180, c), 60 * COIN);
    // Later the legacy tier is 7.5 (above 604,800): halved once, then again
    // 985,500 blocks after the first halving.
    BOOST_CHECK_EQUAL(GetBlockSubsidy(f + 180 + 985499, c), 375 * COIN / 100);
    BOOST_CHECK_EQUAL(GetBlockSubsidy(f + 180 + 985500, c), 1875 * COIN / 1000);
}

BOOST_AUTO_TEST_CASE(mainnet_first_halving_is_the_regular_interval)
{
    // Mainnet leaves digiwage_first_halving_interval unset, so halvings stay
    // at multiples of nSubsidyHalvingInterval from the fork.
    const auto main = CChainParams::Main();
    const Consensus::Params& c = main->GetConsensus();
    BOOST_CHECK_EQUAL(c.digiwage_first_halving_interval, 0);
    const int f = c.digiwage_halving_start_height;
    BOOST_CHECK_EQUAL(GetBlockSubsidy(f + 985499, c), 75 * COIN / 10);
    BOOST_CHECK_EQUAL(GetBlockSubsidy(f + 985500, c), 375 * COIN / 100);
}

BOOST_AUTO_TEST_CASE(paritynet_is_isolated_copy_of_testnet)
{
    const auto test = CChainParams::TestNet();
    CChainParams::ParityNetOptions opts;
    opts.port = 47101;
    opts.contract_height = 500;
    opts.hardening_height = 420;
    opts.halving_start_height = 500;
    opts.halving_interval = 20;
    const auto parity = CChainParams::ParityNet(opts);
    const Consensus::Params& c = parity->GetConsensus();

    // Same chain as testnet's genesis, but can never talk to the real testnet.
    BOOST_CHECK(parity->GenesisBlock().GetHash() == test->GenesisBlock().GetHash());
    BOOST_CHECK(memcmp(parity->MessageStart(), test->MessageStart(), 4) != 0);
    BOOST_CHECK(memcmp(parity->MessageStart(), CChainParams::Main()->MessageStart(), 4) != 0);
    BOOST_CHECK(parity->DNSSeeds().empty());
    BOOST_CHECK(parity->FixedSeeds().empty());
    BOOST_CHECK_EQUAL(parity->GetDefaultPort(), 47101);

    BOOST_CHECK_EQUAL(c.digiwage_contract_height, 500);
    BOOST_CHECK_EQUAL(c.nShanghaiHeight, 500);
    BOOST_CHECK_EQUAL(c.nEnableHeaderSignatureHeight, 500);
    BOOST_CHECK_EQUAL(c.SegwitHeight, 500);
    BOOST_CHECK_EQUAL(c.digiwage_stake_hardening_height, 420);
    BOOST_CHECK_EQUAL(c.nOfflineStakeHeight, std::numeric_limits<int>::max());
    BOOST_CHECK(c.digiwage_cold_staking_allowed);
    // Legacy consensus is testnet's.
    BOOST_CHECK_EQUAL(c.digiwage_last_pow_height, test->GetConsensus().digiwage_last_pow_height);
    BOOST_CHECK_EQUAL(c.digiwage_rhf_height, test->GetConsensus().digiwage_rhf_height);
    BOOST_CHECK_EQUAL(c.digiwage_stake_min_depth, test->GetConsensus().digiwage_stake_min_depth);
    // Live-testable halving of the 120 COIN tier the parity net is in.
    BOOST_CHECK_EQUAL(GetBlockSubsidy(499, c), 120 * COIN);
    BOOST_CHECK_EQUAL(GetBlockSubsidy(500, c), 120 * COIN);
    BOOST_CHECK_EQUAL(GetBlockSubsidy(519, c), 120 * COIN);
    BOOST_CHECK_EQUAL(GetBlockSubsidy(520, c), 60 * COIN);
    BOOST_CHECK_EQUAL(GetBlockSubsidy(540, c), 30 * COIN);
    BOOST_CHECK_EQUAL(GetBlockSubsidy(620, c), 120 * COIN >> 6);
    BOOST_CHECK_EQUAL(GetBlockSubsidy(639, c), 120 * COIN >> 6);
    BOOST_CHECK_EQUAL(GetBlockSubsidy(640, c), 0);
    BOOST_CHECK_EQUAL(GetBlockSubsidy(10000, c), 0);
}

BOOST_AUTO_TEST_SUITE_END()
