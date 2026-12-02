// Copyright (c) 2010 Satoshi Nakamoto
// Copyright (c) 2009-2021 The Bitcoin Core developers
// Copyright (c) 2026 The DigiWage developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <kernel/chainparams.h>

#include <chainparamsseeds.h>
#include <consensus/amount.h>
#include <consensus/merkle.h>
#include <consensus/params.h>
#include <consensus/consensus.h>
#include <hash.h>
#include <chainparamsbase.h>
#include <logging.h>
#include <primitives/block.h>
#include <primitives/transaction.h>
#include <script/interpreter.h>
#include <script/script.h>
#include <uint256.h>
#include <tinyformat.h>
#include <util/strencodings.h>
#include <util/convert.h>

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <limits>
#include <type_traits>

///////////////////////////////////////////// // digiwage
#include <libdevcore/SHA3.h>
#include <libdevcore/RLP.h>
#include "arith_uint256.h"
/////////////////////////////////////////////

static CBlock CreateGenesisBlock(const char* pszTimestamp, const CScript& genesisOutputScript, uint32_t nTime, uint32_t nNonce, uint32_t nBits, int32_t nVersion, const CAmount& genesisReward, bool digiwage)
{
    CMutableTransaction txNew;
    txNew.nVersion = 1;
    txNew.vin.resize(1);
    txNew.vout.resize(1);
    txNew.vin[0].scriptSig = digiwage
        ? CScript() << 486604799 << CScriptNum(4) << std::vector<unsigned char>((const unsigned char*)pszTimestamp, (const unsigned char*)pszTimestamp + strlen(pszTimestamp))
        : CScript() << 00 << 488804799 << CScriptNum(4) << std::vector<unsigned char>((const unsigned char*)pszTimestamp, (const unsigned char*)pszTimestamp + strlen(pszTimestamp));
    txNew.vout[0].nValue = genesisReward;
    txNew.vout[0].scriptPubKey = genesisOutputScript;

    CBlock genesis;
    genesis.nTime    = nTime;
    genesis.nBits    = nBits;
    genesis.nNonce   = nNonce;
    genesis.nVersion = nVersion;
    genesis.vtx.push_back(MakeTransactionRef(std::move(txNew)));
    genesis.hashPrevBlock.SetNull();
    genesis.hashMerkleRoot = BlockMerkleRoot(genesis);
    genesis.hashStateRoot = uint256(h256Touint(dev::h256("e965ffd002cd6ad0e2dc402b8044de833e06b23127ea8c3d80aec91410771495"))); // digiwage
    genesis.hashUTXORoot = uint256(h256Touint(dev::sha3(dev::rlp("")))); // digiwage
    return genesis;
}

/**
 * Build the genesis block. Note that the output of its generation
 * transaction cannot be spent since it did not originally exist in the
 * database.
 *
 * CBlock(hash=000000000019d6, ver=1, hashPrevBlock=00000000000000, hashMerkleRoot=4a5e1e, nTime=1231006505, nBits=1d00ffff, nNonce=2083236893, vtx=1)
 *   CTransaction(hash=4a5e1e, ver=1, vin.size=1, vout.size=1, nLockTime=0)
 *     CTxIn(COutPoint(000000, -1), coinbase 04ffff001d0104455468652054696d65732030332f4a616e2f32303039204368616e63656c6c6f72206f6e206272696e6b206f66207365636f6e64206261696c6f757420666f722062616e6b73)
 *     CTxOut(nValue=50.00000000, scriptPubKey=0x5F1DF16B2B704C8A578D0B)
 *   vMerkleTree: 4a5e1e
 */
static CBlock CreateGenesisBlock(uint32_t nTime, uint32_t nNonce, uint32_t nBits, int32_t nVersion, const CAmount& genesisReward, bool digiwage = false)
{
    const char* pszTimestamp = digiwage ? "Blockchain can change humanity for good" : "Sep 02, 2017 Bitcoin breaks $5,000 in latest price frenzy";
    const CScript genesisOutputScript = CScript() << ParseHex(digiwage
        ? "04682170b57e85aeae3ee34f858112040a933f6c48402620be4db4796e26f7d11d481f6ad9f05c471f8414c7ad7e1a90562906cff8b8c8b159666fbc4ff5af6904"
        : "040d61d8653448c98731ee5fffd303c15e71ec2057b77f11ab3601979728cdaff2d68afbba14e4fa0bc44f2072b0b23ef63717f8cdfbe58dcd33f32b6afe98741a") << OP_CHECKSIG;
    return CreateGenesisBlock(pszTimestamp, genesisOutputScript, nTime, nNonce, nBits, nVersion, genesisReward, digiwage);
}

/**
 * Main network on which people trade goods and services.
 */
class CMainParams : public CChainParams {
public:
    CMainParams() {
        consensus.digiwage_history = true;
        consensus.digiwage_legacy_chain = true;
        consensus.digiwage_stake_modifier_v2_height = 1551945;
        consensus.digiwage_zerocoin_height = 1551955;
        consensus.digiwage_rhf_height = 1552000;
        // Scheduled native-EVM hard fork. Version-6 blocks commit the EVM
        // state/UTXO roots and the stake prevout in their header.
        consensus.digiwage_contract_height = 4000000;
        // Halving starts at the contract fork: the frozen 7.5 COIN tier
        // begins actually decaying from that height, every
        // nSubsidyHalvingInterval blocks (985500 x 60 s = ~1.9 years).
        consensus.digiwage_halving_start_height = consensus.digiwage_contract_height;
        // Stake hardening (see consensus/params.h). Active at the latest from
        // the contract fork. TODO(release): if the v2 hardening release ships
        // first, set this to the v2 height_start_StakeHardening (they must be
        // equal).
        consensus.digiwage_stake_hardening_height = consensus.digiwage_contract_height;
        consensus.digiwage_stake_min_depth = 600;
        consensus.digiwage_pos_limit_v2 = uint256S("00000fffffffffffffffffffffffffffffffffffffffffffffffffffffffffff");
        strNetworkID = CBaseChainParams::MAIN;
        consensus.signet_blocks = false;
        consensus.signet_challenge.clear();
        consensus.nSubsidyHalvingInterval = 985500; // ~1.9 years at 60 s blocks
        // Digiwage does not inherit DigiWage's historical script exception.
        consensus.BIP34Height = 1;
        consensus.BIP34Hash = uint256S("0x000009f854e700ab62642c7d3e94be65a1d8c112384f5edfb4b2b3fa3fecaef6");
        consensus.BIP65Height = 1552000;
        consensus.BIP66Height = std::numeric_limits<int>::max();
        // CSV (BIP68 sequence locks, BIP112 OP_CHECKSEQUENCEVERIFY, BIP113
        // median time past) activates with the contract fork, together with
        // SegWit and Taproot, so time-locked witness scripts are enforced.
        consensus.CSVHeight = consensus.digiwage_contract_height;
        // SegWit (and with it Taproot/tapscript, whose script flags are always
        // on from the contract fork) activates with the contract fork, enabling
        // native witness transactions and Ordinals-style inscriptions. Below the
        // fork v3 validates with the legacy v2 script flags (no witness).
        consensus.SegwitHeight = consensus.digiwage_contract_height;
        consensus.MinBIP9WarningHeight = std::numeric_limits<int>::max();
        consensus.QIP5Height = consensus.digiwage_contract_height;
        consensus.QIP6Height = consensus.digiwage_contract_height;
        consensus.QIP7Height = consensus.digiwage_contract_height;
        consensus.QIP9Height = std::numeric_limits<int>::max();
        // Offline (delegated / super-) staking is disabled on mainnet for the
        // contract fork: DigiWage PoS blocks are validated by
        // CheckDigiwageKernel, which requires prevoutStake == vtx[1]->vin[0]
        // from the fork and never runs the proof-of-delegation / fee checks in
        // CheckProofOfStake, so delegated blocks would be rejected and their
        // safety rules unenforced. To be enabled in a later fork once
        // delegated blocks are validated properly.
        consensus.nOfflineStakeHeight = std::numeric_limits<int>::max();
        consensus.nReduceBlocktimeHeight = std::numeric_limits<int>::max();
        consensus.nMuirGlacierHeight = consensus.digiwage_contract_height;
        consensus.nLondonHeight = consensus.digiwage_contract_height;
        consensus.nShanghaiHeight = consensus.digiwage_contract_height;
        consensus.powLimit = uint256S("00000fffffffffffffffffffffffffffffffffffffffffffffffffffffffffff");
        consensus.posLimit = uint256S("000000ffffffffffffffffffffffffffffffffffffffffffffffffffffffffff");
        consensus.QIP9PosLimit = uint256S("0000000000001fffffffffffffffffffffffffffffffffffffffffffffffffff"); // The new POS-limit activated after QIP9
        consensus.RBTPosLimit = uint256S("0000000000003fffffffffffffffffffffffffffffffffffffffffffffffffff");
        consensus.nPowTargetTimespan = 40 * 60;
        consensus.nPowTargetTimespanV2 = 4000;
        consensus.nRBTPowTargetTimespan = 1000;
        consensus.nPowTargetSpacing = 60;
        consensus.nRBTPowTargetSpacing = 32;
        consensus.fPowAllowMinDifficultyBlocks = false;
        consensus.fPowNoRetargeting = false;
        consensus.fPoSNoRetargeting = false;
        consensus.nRuleChangeActivationThreshold = 1815; // 90% of 2016
        consensus.nMinerConfirmationWindow = 2016; // nPowTargetTimespan / nPowTargetSpacing
        consensus.vDeployments[Consensus::DEPLOYMENT_TESTDUMMY].bit = 28;
        consensus.vDeployments[Consensus::DEPLOYMENT_TESTDUMMY].nStartTime = Consensus::BIP9Deployment::NEVER_ACTIVE;
        consensus.vDeployments[Consensus::DEPLOYMENT_TESTDUMMY].nTimeout = Consensus::BIP9Deployment::NO_TIMEOUT;
        consensus.vDeployments[Consensus::DEPLOYMENT_TESTDUMMY].min_activation_height = 0; // No activation delay

        // Taproot (BIPs 340-342): the script rules are enforced from the
        // contract fork through the block script flags, and witness spends
        // only exist from SegwitHeight (= the contract fork), so report the
        // deployment as active.
        consensus.vDeployments[Consensus::DEPLOYMENT_TAPROOT].bit = 2;
        consensus.vDeployments[Consensus::DEPLOYMENT_TAPROOT].nStartTime = Consensus::BIP9Deployment::ALWAYS_ACTIVE;
        consensus.vDeployments[Consensus::DEPLOYMENT_TAPROOT].nTimeout = Consensus::BIP9Deployment::NO_TIMEOUT;
        consensus.vDeployments[Consensus::DEPLOYMENT_TAPROOT].min_activation_height = 0; // No activation delay

        consensus.nMinimumChainWork = uint256{};
        consensus.defaultAssumeValid = uint256{};

        /**
         * The message start string is designed to be unlikely to occur in normal data.
         * The characters are rarely used upper ASCII, not valid as UTF-8, and produce
         * a large 32-bit integer with any alignment.
         */
        pchMessageStart[0] = 0xc1;
        pchMessageStart[1] = 0xf4;
        pchMessageStart[2] = 0xa7;
        pchMessageStart[3] = 0xd6;
        nDefaultPort = 46003;
        nPruneAfterHeight = 100000;
        m_assumed_blockchain_size = 21;
        m_assumed_chain_state_size = 1;

        genesis = CreateGenesisBlock(1522130562, 3706113, 0x1e0ffff0, 1, 120 * COIN, true);
        consensus.hashGenesisBlock = genesis.GetHash();
        assert(consensus.hashGenesisBlock == uint256S("0x000009f854e700ab62642c7d3e94be65a1d8c112384f5edfb4b2b3fa3fecaef6"));
        assert(genesis.hashMerkleRoot == uint256S("0xdda70dbacbeeb39750532e69dad0a0025c16e9bcc7ca412cf12a988d0020309d"));

        // Note that of those which support the service bits prefix, most only support a subset of
        // possible options.
        // This is fine at runtime as we'll fall back to using them as an addrfetch if they don't support the
        // service bits we want, but we should get them updated to support all service bits wanted by any
        // release ASAP to avoid it where possible.
        // Public Digiwage peers verified against protocol 80810.
        vSeeds.emplace_back("185.197.194.5");

        base58Prefixes[PUBKEY_ADDRESS] = std::vector<unsigned char>(1,30);
        base58Prefixes[SCRIPT_ADDRESS] = std::vector<unsigned char>(1,90);
        base58Prefixes[SECRET_KEY] =     std::vector<unsigned char>(1,89);
        base58Prefixes[EXT_PUBLIC_KEY] = {0x02, 0x2D, 0x25, 0x33};
        base58Prefixes[EXT_SECRET_KEY] = {0x02, 0x21, 0x31, 0x2B};

        bech32_hrp = "dw";

        vFixedSeeds.clear();

        fDefaultConsistencyChecks = false;
        fRequireStandard = true;
        fMineBlocksOnDemand = false;
        m_is_test_chain = false;
        m_is_mockable_chain = false;
        fHasHardwareWalletSupport = false; // no DigiWage hardware wallet app yet

        checkpointData = {
            {
                {0, uint256S("0x000009f854e700ab62642c7d3e94be65a1d8c112384f5edfb4b2b3fa3fecaef6")},
                {101, uint256S("0x000009f56b8dcc1904ef14a92fb1c7c66d89f2f300d27856e15ed4b78d9fef24")},
                {235000, uint256S("0x25961563bc9afae2b7ed3bc8dc61da40185bbe86096d687f746c632a885a1e01")},
                {435000, uint256S("0x6133435a7be2ca1c81172b19febd7ccd7825a3c6f5fdf41cdb673d77a54437c3")},
                {1474750, uint256S("0x2ef62243cc7ed03a111142ef0bb88cb34a92e9c4a42eec872def42461ad3be49")},
                {1722471, uint256S("0xffc8f35b3e7580c9ccd618c3028304751dcad0acb967d7e170a175b1f4415e51")},
                {1998808, uint256S("0x5f7cca9c8a121558d002c0a0e70a624ab8f1065e03f66e161d924c412ef17d73")},
                {2011680, uint256S("0x90f704de7f2cbe843d28644790612c5d6623966d14fd53069026a7faa7533442")},
            }
        };

        m_assumeutxo_data = MapAssumeutxo{
         // TODO to be specified in a future patch.
        };

        chainTxData = ChainTxData{
            // Data as of block 3dc42fcf2e731093ee9b3cbaa2df07d8b8638cdea77758bb28b1130f504a7f43 (height 3142000)
            .nTime    = 1693268288, // * UNIX timestamp of last known number of transactions
            .nTxCount = 10429839, // * total number of transactions between genesis and that timestamp
            .dTxRate  = 0.07664262206369668, // * estimated number of transactions per second after that timestamp
        };

        consensus.nBlocktimeDownscaleFactor = 4;
        consensus.nCoinbaseMaturity = 100;
        consensus.nRBTCoinbaseMaturity = consensus.nBlocktimeDownscaleFactor*500;
        consensus.nSubsidyHalvingIntervalV2 = consensus.nBlocktimeDownscaleFactor*985500; // digiwage halving every 4 years (nSubsidyHalvingInterval * nBlocktimeDownscaleFactor)

        consensus.nLastPOWBlock = 1000;
        consensus.nLastBigReward = 5000;
        consensus.nMPoSRewardRecipients = 10;
        consensus.nFirstMPoSBlock = consensus.nLastPOWBlock + 
                                    consensus.nMPoSRewardRecipients + 
                                    consensus.nCoinbaseMaturity;
        consensus.nLastMPoSBlock = 679999;


        consensus.nFixUTXOCacheHFHeight = 100000;
        // Header signatures activate with v6 blocks at the contract fork,
        // same as testnet.
        consensus.nEnableHeaderSignatureHeight = consensus.digiwage_contract_height;
        consensus.nCheckpointSpan = consensus.nCoinbaseMaturity;
        consensus.nRBTCheckpointSpan = consensus.nRBTCoinbaseMaturity;
        consensus.delegationsAddress = uint160(ParseHex("0000000000000000000000000000000000000086")); // Delegations contract for offline staking
        consensus.podMessageMagic = POD_MESSAGE_MAGIC;
        consensus.nStakeTimestampMask = 15;
        consensus.nRBTStakeTimestampMask = 3;
    }
};

/**
 * DigiWage testnet (-testnet / -chain=test): the public, ongoing test
 * network, with its own fresh genesis block. Legacy v2 nodes produce its
 * pre-fork blocks (v3/v4/v5 headers), the same as mainnet, and v3 takes
 * over at the contract fork (v6 blocks). Consensus rules below mirror the
 * legacy testnet's (CTestNetParams in the v2 codebase), since this network
 * follows the same v2-then-v3 lifecycle; only the genesis, fork heights and
 * network identity are testnet's own.
 */
class CTestNetParams : public CMainParams {
public:
    CTestNetParams() {
        strNetworkID = CBaseChainParams::TESTNET;
        consensus.digiwage_stake_modifier_v2_height = 320;
        consensus.digiwage_zerocoin_height = 250;
        consensus.digiwage_rhf_height = 350;
        consensus.digiwage_contract_height = 1000;
        // Deliberately NOT activating halving here. CMainParams sets
        // digiwage_halving_start_height from its own contract height, so it
        // must be reset explicitly (inheriting it would start halving at
        // 4,000,000). This testnet runs long-term alongside mainnet, so its
        // subsidy must never reach zero. The halving mechanism is covered by
        // digiwage_halving_activates_and_caps_at_zero
        // (src/test/digiwage_header_tests.cpp) and exercised live on the
        // -paritynet test network.
        consensus.digiwage_halving_start_height = std::numeric_limits<int>::max();
        // SegWit: the live testnet is already past its contract fork, so it
        // must not inherit mainnet's SegwitHeight (4,000,000) and must not
        // activate retroactively. TODO(release): choose a future height.
        consensus.SegwitHeight = std::numeric_limits<int>::max();
        // Same for CSV (mainnet activates it at the contract fork).
        // TODO(release): choose a future height together with SegWit.
        consensus.CSVHeight = std::numeric_limits<int>::max();
        // TODO(release): set the testnet stake-hardening height (must equal
        // the v2 testnet height_start_StakeHardening). Never re-validates the
        // existing testnet history while unset.
        consensus.digiwage_stake_hardening_height = std::numeric_limits<int>::max();
        consensus.digiwage_stake_min_depth = 50;
        consensus.digiwage_last_pow_height = 200;
        // Legacy GetNextWorkRequired uses the PoS retarget once the previous
        // block reaches height_last_PoW.
        consensus.digiwage_pos_retarget_prev_height = 200;
        consensus.digiwage_stake_modifier_new_selection_height = 300;
        consensus.digiwage_target_spacing = 30;
        consensus.digiwage_target_timespan = 30 * 60;
        consensus.digiwage_target_timespan_v2 = 15 * 60;
        consensus.digiwage_time_slot = 5;
        // A five minute stake age is shorter than the 2087 second modifier
        // selection interval, so legacy stakes do hit the zero modifier.
        consensus.digiwage_old_modifier_zero_fallback = true;
        consensus.digiwage_zerocoin_time_start = 1501776000; // legacy testnet ZC_TimeStart
        // SPORK_17_COLDSTAKING_ENFORCEMENT is off on the legacy testnet.
        consensus.digiwage_cold_staking_allowed = false;

        consensus.BIP65Height = consensus.digiwage_rhf_height; // height_start_BIP65 = height_RHF
        consensus.QIP5Height = consensus.digiwage_contract_height;
        consensus.QIP6Height = consensus.digiwage_contract_height;
        consensus.QIP7Height = consensus.digiwage_contract_height;
        consensus.nMuirGlacierHeight = consensus.digiwage_contract_height;
        consensus.nLondonHeight = consensus.digiwage_contract_height;
        consensus.nShanghaiHeight = consensus.digiwage_contract_height;
        // Mainnet is past its UTXO cache fix long before the contract fork; do the same here.
        consensus.nFixUTXOCacheHFHeight = 0;
        // Header signatures with v6, offline staking (the delegations contract
        // is deployed in that block) 100 blocks later.
        consensus.nEnableHeaderSignatureHeight = consensus.digiwage_contract_height;
        consensus.nOfflineStakeHeight = consensus.digiwage_contract_height + 100;
        // The delegations contract is already deployed on this testnet with the
        // original PoD prefix; changing it would invalidate the existing chain.
        consensus.podMessageMagic = TESTNET_POD_MESSAGE_MAGIC;
        // Dark Gravity Wave spacing (legacy nTargetSpacing).
        consensus.nPowTargetSpacing = 30;

        pchMessageStart[0] = 0xb4;
        pchMessageStart[1] = 0xd9;
        pchMessageStart[2] = 0x7e;
        pchMessageStart[3] = 0xe2;
        // Deliberately outside mainnet's 46xxx range so it's never mistaken
        // for mainnet.
        nDefaultPort = 37003;
        nPruneAfterHeight = 1000;
        m_assumed_blockchain_size = 1;
        m_assumed_chain_state_size = 1;

        // Built by the v2 codebase as well (same construction as mainnet's
        // genesis: version 1 header, Quark hash).
        const char* timestamp = "DigiWage testnet 07 Oct 2026: genesis from the v2 codebase";
        const CScript output = CScript() << ParseHex("04682170b57e85aeae3ee34f858112040a933f6c48402620be4db4796e26f7d11d481f6ad9f05c471f8414c7ad7e1a90562906cff8b8c8b159666fbc4ff5af6904") << OP_CHECKSIG;
        genesis = CreateGenesisBlock(timestamp, output, 1791331200, 3503134, 0x1e0ffff0, 1, 120 * COIN, true);
        consensus.hashGenesisBlock = genesis.GetHash();
        assert(consensus.hashGenesisBlock == uint256S("0x00000fe47393963de56853012882fd1d260656affca9ccad8f79389bf882d462"));
        assert(genesis.hashMerkleRoot == uint256S("0xfa9f7e6d88345be6c5e3b83fefee899647bf875024779ce10c7f010e95d39eae"));
        consensus.BIP34Hash = consensus.hashGenesisBlock;

        vFixedSeeds.clear();
        vSeeds.clear();
        vSeeds.emplace_back("194.163.172.250");
        vSeeds.emplace_back("185.197.194.5");

        base58Prefixes[PUBKEY_ADDRESS] = std::vector<unsigned char>(1,127); // t...
        base58Prefixes[SCRIPT_ADDRESS] = std::vector<unsigned char>(1,125); // s...
        base58Prefixes[SECRET_KEY] =     std::vector<unsigned char>(1,247);
        base58Prefixes[EXT_PUBLIC_KEY] = {0x04, 0x31, 0x99, 0xdf}; // tdwp...
        base58Prefixes[EXT_SECRET_KEY] = {0x04, 0x31, 0x99, 0xf4}; // tdws...

        bech32_hrp = "tdw";

        // Only standard transactions relay here, same as mainnet.
        m_is_test_chain = true;

        checkpointData = {
            {
                {0, consensus.hashGenesisBlock},
            }
        };
        chainTxData = ChainTxData{0, 0, 0};

        consensus.nCoinbaseMaturity = 10;
        consensus.nLastPOWBlock = 200;
        consensus.nFirstMPoSBlock = consensus.nLastPOWBlock +
                                    consensus.nMPoSRewardRecipients +
                                    consensus.nCoinbaseMaturity;
        // Legacy stakers keep the whole reward: no MPoS range.
        consensus.nLastMPoSBlock = consensus.nFirstMPoSBlock;
        // Legacy DEFAULT_MAX_REORG_DEPTH.
        consensus.nCheckpointSpan = 100;
    }
};

/**
 * -testnet -paritynet: a private copy of testnet for local v2 -> v3 migration
 * testing. It keeps testnet's genesis and every legacy consensus rule (so the
 * v2 codebase's matching -paritynet mode produces a chain v3 must accept), but
 * has its own network identity and no seeds so it can never join the real
 * testnet, and the fork heights can be lowered. Mainnet decisions are
 * mirrored where testnet differs: cold staking allowed, offline staking off.
 */
class CParityNetParams : public CTestNetParams {
public:
    explicit CParityNetParams(const CChainParams::ParityNetOptions& opts) {
        pchMessageStart[0] = 0xd7;
        pchMessageStart[1] = 0x3a;
        pchMessageStart[2] = 0x91;
        pchMessageStart[3] = 0x5c;
        nDefaultPort = opts.port;
        vSeeds.clear();
        vFixedSeeds.clear();

        consensus.digiwage_contract_height = opts.contract_height;
        consensus.QIP5Height = consensus.digiwage_contract_height;
        consensus.QIP6Height = consensus.digiwage_contract_height;
        consensus.QIP7Height = consensus.digiwage_contract_height;
        consensus.nMuirGlacierHeight = consensus.digiwage_contract_height;
        consensus.nLondonHeight = consensus.digiwage_contract_height;
        consensus.nShanghaiHeight = consensus.digiwage_contract_height;
        consensus.nEnableHeaderSignatureHeight = consensus.digiwage_contract_height;
        consensus.SegwitHeight = consensus.digiwage_contract_height; // as on mainnet
        consensus.CSVHeight = consensus.digiwage_contract_height; // as on mainnet
        consensus.nOfflineStakeHeight = opts.offline_stake_height;
        consensus.podMessageMagic = POD_MESSAGE_MAGIC; // as on mainnet
        consensus.digiwage_stake_hardening_height = opts.hardening_height;
        consensus.digiwage_halving_start_height = opts.halving_start_height;
        if (opts.halving_interval > 0) consensus.nSubsidyHalvingInterval = opts.halving_interval;
        // Mainnet has SPORK_17 (cold staking) active; mirror it.
        consensus.digiwage_cold_staking_allowed = true;
    }
};

/**
 * Signet: test network with an additional consensus parameter (see BIP325).
 */
class SigNetParams : public CChainParams {
public:
    explicit SigNetParams(const SigNetOptions& options)
    {
        std::vector<uint8_t> bin;
        vSeeds.clear();

        if (!options.challenge) {
            bin = ParseHex("51210276aa67f74d27c3dcd4be86ca8375a4d70b1e00f7787451d8445c647a3c099ee7210276aa67f74d27c3dcd4be86ca8375a4d70b1e00f7787451d8445c647a3c099ee752ae");

            consensus.nMinimumChainWork = uint256{};
            consensus.defaultAssumeValid = uint256{};
            m_assumed_blockchain_size = 1;
            m_assumed_chain_state_size = 0;
            chainTxData = ChainTxData{
                // Data from RPC: getchaintxstats 4096 0000004429ef154f7e00b4f6b46bfbe2d2678ecd351d95bbfca437ab9a5b84ec
                .nTime    = 0,
                .nTxCount = 0,
                .dTxRate  = 0,
            };
        } else {
            bin = *options.challenge;
            consensus.nMinimumChainWork = uint256{};
            consensus.defaultAssumeValid = uint256{};
            m_assumed_blockchain_size = 0;
            m_assumed_chain_state_size = 0;
            chainTxData = ChainTxData{
                0,
                0,
                0,
            };
            LogPrintf("Signet with challenge %s\n", HexStr(bin));
        }

        if (options.seeds) {
            vSeeds = *options.seeds;
        }

        strNetworkID = CBaseChainParams::SIGNET;
        consensus.signet_blocks = true;
        consensus.signet_challenge.assign(bin.begin(), bin.end());
        consensus.nSubsidyHalvingInterval = 985500;
        consensus.BIP34Height = 1;
        consensus.BIP34Hash = uint256{};
        consensus.BIP65Height = 1;
        consensus.BIP66Height = 1;
        consensus.CSVHeight = 1;
        consensus.SegwitHeight = 1;
        consensus.QIP5Height = 0;
        consensus.QIP6Height = 0;
        consensus.QIP7Height = 0;
        consensus.QIP9Height = 0;
        consensus.nOfflineStakeHeight = 1;
        consensus.nReduceBlocktimeHeight = 0;
        consensus.nMuirGlacierHeight = 0;
        consensus.nLondonHeight = 0;
        consensus.nShanghaiHeight = 0;
        consensus.powLimit = uint256S("0000ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff");
        consensus.posLimit = uint256S("0000ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff");
        consensus.QIP9PosLimit = uint256S("0000000000001fffffffffffffffffffffffffffffffffffffffffffffffffff"); // The new POS-limit activated after QIP9
        consensus.RBTPosLimit = uint256S("0000000000003fffffffffffffffffffffffffffffffffffffffffffffffffff");
        consensus.nPowTargetTimespan = 16 * 60; // 16 minutes
        consensus.nPowTargetTimespanV2 = 4000;
        consensus.nRBTPowTargetTimespan = 1000;
        consensus.nPowTargetSpacing = 2 * 64;
        consensus.nRBTPowTargetSpacing = 32;
        consensus.fPowAllowMinDifficultyBlocks = false;
        consensus.fPowNoRetargeting = true;
        consensus.fPoSNoRetargeting = false;
        consensus.nRuleChangeActivationThreshold = 1815; // 90% of 2016
        consensus.nMinerConfirmationWindow = 2016; // nPowTargetTimespan / nPowTargetSpacing
        consensus.MinBIP9WarningHeight = 0;
        consensus.vDeployments[Consensus::DEPLOYMENT_TESTDUMMY].bit = 28;
        consensus.vDeployments[Consensus::DEPLOYMENT_TESTDUMMY].nStartTime = Consensus::BIP9Deployment::NEVER_ACTIVE;
        consensus.vDeployments[Consensus::DEPLOYMENT_TESTDUMMY].nTimeout = Consensus::BIP9Deployment::NO_TIMEOUT;
        consensus.vDeployments[Consensus::DEPLOYMENT_TESTDUMMY].min_activation_height = 0; // No activation delay

        // Activation of Taproot (BIPs 340-342)
        consensus.vDeployments[Consensus::DEPLOYMENT_TAPROOT].bit = 2;
        consensus.vDeployments[Consensus::DEPLOYMENT_TAPROOT].nStartTime = Consensus::BIP9Deployment::ALWAYS_ACTIVE;
        consensus.vDeployments[Consensus::DEPLOYMENT_TAPROOT].nTimeout = Consensus::BIP9Deployment::NO_TIMEOUT;
        consensus.vDeployments[Consensus::DEPLOYMENT_TAPROOT].min_activation_height = 0; // No activation delay

        // message start is defined as the first 4 bytes of the sha256d of the block script
        HashWriter h{};
        h << consensus.signet_challenge;
        uint256 hash = h.GetHash();
        memcpy(pchMessageStart, hash.begin(), 4);

        nDefaultPort = 33888;
        nPruneAfterHeight = 1000;

        genesis = CreateGenesisBlock(1623662135, 7377285, 0x1f00ffff, 1, 50 * COIN);
        consensus.hashGenesisBlock = genesis.GetHash();
        assert(consensus.hashGenesisBlock == uint256S("0x06a9b5d1753f199fece459fab4a5b4ecea7eff763c20cfd86ed73a2b891dc7b8"));
        assert(genesis.hashMerkleRoot == uint256S("0xed34050eb5909ee535fcb07af292ea55f3d2f291187617b44d3282231405b96d"));

        vFixedSeeds.clear();

        base58Prefixes[PUBKEY_ADDRESS] = std::vector<unsigned char>(1,122);
        base58Prefixes[SCRIPT_ADDRESS] = std::vector<unsigned char>(1,110);
        base58Prefixes[SECRET_KEY] =     std::vector<unsigned char>(1,239);
        base58Prefixes[EXT_PUBLIC_KEY] = {0x04, 0x35, 0x87, 0xCF};
        base58Prefixes[EXT_SECRET_KEY] = {0x04, 0x35, 0x83, 0x94};

        bech32_hrp = "td";

        fDefaultConsistencyChecks = false;
        fRequireStandard = true;
        fMineBlocksOnDemand = false;
        m_is_test_chain = true;
        m_is_mockable_chain = false;

        consensus.nBlocktimeDownscaleFactor = 4;
        consensus.nCoinbaseMaturity = 500;
        consensus.nRBTCoinbaseMaturity = consensus.nBlocktimeDownscaleFactor*500;
        consensus.nSubsidyHalvingIntervalV2 = consensus.nBlocktimeDownscaleFactor*985500; // digiwage halving every 4 years (nSubsidyHalvingInterval * nBlocktimeDownscaleFactor)

        consensus.nLastPOWBlock = 0x7fffffff;
        consensus.nLastBigReward = 5000;
        consensus.nMPoSRewardRecipients = 10;
        consensus.nFirstMPoSBlock = 5000;
        consensus.nLastMPoSBlock = 0;

        consensus.nFixUTXOCacheHFHeight = 0;
        consensus.nEnableHeaderSignatureHeight = 0;
        consensus.nCheckpointSpan = consensus.nCoinbaseMaturity;
        consensus.nRBTCheckpointSpan = consensus.nRBTCoinbaseMaturity;
        consensus.delegationsAddress = uint160(ParseHex("0000000000000000000000000000000000000086")); // Delegations contract for offline staking
        consensus.podMessageMagic = POD_MESSAGE_MAGIC;
        consensus.nStakeTimestampMask = 15;
        consensus.nRBTStakeTimestampMask = 3;
    }
};

/**
 * Regression test: intended for private networks only. Has minimal difficulty to ensure that
 * blocks can be found instantly.
 */
class CRegTestParams : public CChainParams
{
public:
    explicit CRegTestParams(const RegTestOptions& opts)
    {
        strNetworkID =  CBaseChainParams::REGTEST;
        consensus.signet_blocks = false;
        consensus.signet_challenge.clear();
        consensus.nSubsidyHalvingInterval = 985500;
        consensus.BIP34Height = 1; // Always active unless overridden
        consensus.BIP34Hash = uint256();
        consensus.BIP65Height = 1;  // Always active unless overridden
        consensus.BIP66Height = 1;  // Always active unless overridden
        consensus.CSVHeight = 1;    // Always active unless overridden
        consensus.SegwitHeight = 0; // Always active unless overridden
        consensus.MinBIP9WarningHeight = 0;
        consensus.QIP5Height = 0;
        consensus.QIP6Height = 0;
        consensus.QIP7Height = 0;
        consensus.QIP9Height = 0;
        consensus.nOfflineStakeHeight = 1;
        consensus.nReduceBlocktimeHeight = 0;
        consensus.nMuirGlacierHeight = 0;
        consensus.nLondonHeight = 0;
        consensus.nShanghaiHeight = 0;
        consensus.powLimit = uint256S("7fffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff");
        consensus.posLimit = uint256S("7fffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff");
        consensus.QIP9PosLimit = uint256S("7fffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"); // The new POS-limit activated after QIP9
        consensus.RBTPosLimit = uint256S("7fffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff");
        consensus.nPowTargetTimespan = 16 * 60; // 16 minutes (960 = 832 + 128; multiplier is 832)
        consensus.nPowTargetTimespanV2 = 4000;
        consensus.nRBTPowTargetTimespan = 1000;
        consensus.nPowTargetSpacing = 2 * 64;
        consensus.nRBTPowTargetSpacing = 32;
        consensus.fPowAllowMinDifficultyBlocks = true;
        consensus.fPowNoRetargeting = true;
        consensus.fPoSNoRetargeting = true;
        consensus.nRuleChangeActivationThreshold = 108; // 75% for testchains
        consensus.nMinerConfirmationWindow = 144; // Faster than normal for regtest (144 instead of 2016)

        consensus.vDeployments[Consensus::DEPLOYMENT_TESTDUMMY].bit = 28;
        consensus.vDeployments[Consensus::DEPLOYMENT_TESTDUMMY].nStartTime = 0;
        consensus.vDeployments[Consensus::DEPLOYMENT_TESTDUMMY].nTimeout = Consensus::BIP9Deployment::NO_TIMEOUT;
        consensus.vDeployments[Consensus::DEPLOYMENT_TESTDUMMY].min_activation_height = 0; // No activation delay

        consensus.vDeployments[Consensus::DEPLOYMENT_TAPROOT].bit = 2;
        consensus.vDeployments[Consensus::DEPLOYMENT_TAPROOT].nStartTime = Consensus::BIP9Deployment::ALWAYS_ACTIVE;
        consensus.vDeployments[Consensus::DEPLOYMENT_TAPROOT].nTimeout = Consensus::BIP9Deployment::NO_TIMEOUT;
        consensus.vDeployments[Consensus::DEPLOYMENT_TAPROOT].min_activation_height = 0; // No activation delay

        consensus.nMinimumChainWork = uint256{};
        consensus.defaultAssumeValid = uint256{};

        pchMessageStart[0] = 0xfd;
        pchMessageStart[1] = 0xdd;
        pchMessageStart[2] = 0xc6;
        pchMessageStart[3] = 0xe1;
        nDefaultPort = 23888;
        nPruneAfterHeight = opts.fastprune ? 100 : 1000;
        m_assumed_blockchain_size = 0;
        m_assumed_chain_state_size = 0;

        for (const auto& [dep, height] : opts.activation_heights) {
            switch (dep) {
            case Consensus::BuriedDeployment::DEPLOYMENT_SEGWIT:
                consensus.SegwitHeight = int{height};
                break;
            case Consensus::BuriedDeployment::DEPLOYMENT_HEIGHTINCB:
                consensus.BIP34Height = int{height};
                break;
            case Consensus::BuriedDeployment::DEPLOYMENT_DERSIG:
                consensus.BIP66Height = int{height};
                break;
            case Consensus::BuriedDeployment::DEPLOYMENT_CLTV:
                consensus.BIP65Height = int{height};
                break;
            case Consensus::BuriedDeployment::DEPLOYMENT_CSV:
                consensus.CSVHeight = int{height};
                break;
            }
        }

        for (const auto& [deployment_pos, version_bits_params] : opts.version_bits_parameters) {
            consensus.vDeployments[deployment_pos].nStartTime = version_bits_params.start_time;
            consensus.vDeployments[deployment_pos].nTimeout = version_bits_params.timeout;
            consensus.vDeployments[deployment_pos].min_activation_height = version_bits_params.min_activation_height;
        }

        genesis = CreateGenesisBlock(1504695029, 3, 0x207fffff, 1, 50 * COIN);
        consensus.hashGenesisBlock = genesis.GetHash();
        assert(consensus.hashGenesisBlock == uint256S("0x7f18ad6353b11edb97d2c87c8eaa93e593cc062a34c8b9b55c7cf4da435f3db2"));
        assert(genesis.hashMerkleRoot == uint256S("0xed34050eb5909ee535fcb07af292ea55f3d2f291187617b44d3282231405b96d"));

        vFixedSeeds.clear(); //!< Regtest mode doesn't have any fixed seeds.
        vSeeds.clear();
        vSeeds.emplace_back("dummySeed.invalid.");

        fDefaultConsistencyChecks = true;
        fRequireStandard = true;
        fMineBlocksOnDemand = true;
        m_is_test_chain = true;
        m_is_mockable_chain = true;
        fHasHardwareWalletSupport = true;

        checkpointData = {
            {
                {0, uint256S("7f18ad6353b11edb97d2c87c8eaa93e593cc062a34c8b9b55c7cf4da435f3db2")},
            }
        };

        m_assumeutxo_data = MapAssumeutxo{
         // TODO to be specified in a future patch.
        };

        chainTxData = ChainTxData{
            0,
            0,
            0
        };

        consensus.nBlocktimeDownscaleFactor = 4;
        consensus.nCoinbaseMaturity = 100;
        consensus.nRBTCoinbaseMaturity = 100;
        consensus.nSubsidyHalvingIntervalV2 = consensus.nBlocktimeDownscaleFactor*985500; // digiwage halving every 4 years (nSubsidyHalvingInterval * nBlocktimeDownscaleFactor)

        consensus.nLastPOWBlock = 0x7fffffff;
        consensus.nLastBigReward = 5000;
        consensus.nMPoSRewardRecipients = 10;
        consensus.nFirstMPoSBlock = 5000;
        consensus.nLastMPoSBlock = 0;

        consensus.nFixUTXOCacheHFHeight=0;
        consensus.nEnableHeaderSignatureHeight = 0;

        // Preserve the original delegation checkpoint windows independently
        // of the shorter regtest coinbase maturity.
        consensus.nCheckpointSpan = 500;
        consensus.nRBTCheckpointSpan = consensus.nBlocktimeDownscaleFactor * 500;
        consensus.delegationsAddress = uint160(ParseHex("0000000000000000000000000000000000000086")); // Delegations contract for offline staking
        consensus.podMessageMagic = POD_MESSAGE_MAGIC;
        consensus.nStakeTimestampMask = 15;
        consensus.nRBTStakeTimestampMask = 3;

        base58Prefixes[PUBKEY_ADDRESS] = std::vector<unsigned char>(1,122);
        base58Prefixes[SCRIPT_ADDRESS] = std::vector<unsigned char>(1,110);
        base58Prefixes[SECRET_KEY] =     std::vector<unsigned char>(1,239);
        base58Prefixes[EXT_PUBLIC_KEY] = {0x04, 0x35, 0x87, 0xCF};
        base58Prefixes[EXT_SECRET_KEY] = {0x04, 0x35, 0x83, 0x94};

        bech32_hrp = "rgtd";
    }
};

/**
 * Regression network parameters overwrites for unit testing
 */
class CUnitTestParams : public CRegTestParams
{
public:
    explicit CUnitTestParams(const RegTestOptions& opts)
    : CRegTestParams(opts)
    {
        // Activate the the BIPs for regtest as in Bitcoin
        consensus.BIP34Height = 100000000; // BIP34 has not activated on regtest (far in the future so block v1 are not rejected in tests)
        consensus.BIP34Hash = uint256();
        consensus.BIP65Height = consensus.nBlocktimeDownscaleFactor*500 + 851; // BIP65 activated on regtest (Used in rpc activation tests)
        consensus.BIP66Height = consensus.nBlocktimeDownscaleFactor*500 + 751; // BIP66 activated on regtest (Used in rpc activation tests)
        consensus.QIP6Height = consensus.nBlocktimeDownscaleFactor*500 + 500;
        consensus.QIP7Height = 0; // QIP7 activated on regtest

        // DIGIWAGE have 500 blocks of maturity, increased values for regtest in unit tests in order to correspond with it
        consensus.nSubsidyHalvingInterval = 750;
        consensus.nSubsidyHalvingIntervalV2 = consensus.nBlocktimeDownscaleFactor*750;
        consensus.nRuleChangeActivationThreshold = consensus.nBlocktimeDownscaleFactor*558; // 75% for testchains
        consensus.nMinerConfirmationWindow = consensus.nBlocktimeDownscaleFactor*744; // Faster than normal for regtest (744 instead of 2016)

        consensus.nBlocktimeDownscaleFactor = 4;
        consensus.nCoinbaseMaturity = 500;
        consensus.nRBTCoinbaseMaturity = consensus.nBlocktimeDownscaleFactor*500;

        consensus.nCheckpointSpan = consensus.nCoinbaseMaturity*2; // Increase the check point span for the reorganization tests from 500 to 1000
        consensus.nRBTCheckpointSpan = consensus.nRBTCoinbaseMaturity*2; // Increase the check point span for the reorganization tests from 500 to 1000

        consensus.vDeployments[Consensus::DEPLOYMENT_TAPROOT].bit = 2;
        consensus.vDeployments[Consensus::DEPLOYMENT_TAPROOT].nStartTime = Consensus::BIP9Deployment::ALWAYS_ACTIVE;
        consensus.vDeployments[Consensus::DEPLOYMENT_TAPROOT].nTimeout = Consensus::BIP9Deployment::NO_TIMEOUT;
        consensus.vDeployments[Consensus::DEPLOYMENT_TAPROOT].min_activation_height = 0;

        m_assumeutxo_data = MapAssumeutxo{
            {
                2010,
                {AssumeutxoHash{uint256S("0xf3ad83776715ee9b09a7a43421b6fe17701fb2247370a4ea9fcf0b073639cac9")}, 2010},
            },
            {
                2100,
                {AssumeutxoHash{uint256S("0x677f8902ca481677862d19fbe8c6214f596c8b475aabfe4273361485fc4e6fb4")}, 2100},
            },
        };
    }
};

std::unique_ptr<const CChainParams> CChainParams::SigNet(const SigNetOptions& options)
{
    return std::make_unique<const SigNetParams>(options);
}

std::unique_ptr<const CChainParams> CChainParams::RegTest(const RegTestOptions& options)
{
    return std::make_unique<const CRegTestParams>(options);
}

std::unique_ptr<const CChainParams> CChainParams::Main()
{
    return std::make_unique<const CMainParams>();
}

std::unique_ptr<const CChainParams> CChainParams::ParityNet(const ParityNetOptions& options)
{
    return std::make_unique<const CParityNetParams>(options);
}

std::unique_ptr<const CChainParams> CChainParams::TestNet()
{
    return std::make_unique<const CTestNetParams>();
}

std::unique_ptr<const CChainParams> CChainParams::UnitTest(const RegTestOptions& options)
{
    return std::make_unique<const CUnitTestParams>(options);
}

std::string DelegationsContractCode(const std::string& pod_message_magic, const std::string& code_hex)
{
    // The contract holds the PoD prefix as a Solidity bytes constant:
    //   PUSH1 <len> DUP2 MSTORE PUSH1 0x20 ADD PUSH32 <compact size, prefix, 0x28>
    // (0x28 is the compact size of the 40-character hex staker address that
    // follows the prefix). The hash is built from the stored length, so the
    // constant can be swapped for any prefix that fits in 32 bytes without
    // changing the code size or any jump destination.
    auto prefix_constant = [](const std::string& magic) {
        assert(magic.size() < 0xfd);
        std::string bytes = std::string(1, char(magic.size())) + magic + std::string(1, char(40));
        assert(bytes.size() <= 32);
        return strprintf("60%02x81526020017f%s%s", bytes.size(), HexStr(MakeUCharSpan(bytes)), std::string(2 * (32 - bytes.size()), '0'));
    };
    const std::string from = prefix_constant(TESTNET_POD_MESSAGE_MAGIC);
    const size_t pos = code_hex.find(from);
    assert(pos != std::string::npos && pos % 2 == 0 && code_hex.find(from, pos + 1) == std::string::npos);
    std::string code = code_hex;
    code.replace(pos, from.size(), prefix_constant(pod_message_magic));
    return code;
}
