// Copyright (c) 2010 Satoshi Nakamoto
// Copyright (c) 2009-2014 The Bitcoin developers
// Copyright (c) 2014-2015 The Dash developers
// Copyright (c) 2015-2026 The DIGIWAGE developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "libzerocoin/Params.h"
#include "chainparams.h"
#include "consensus/merkle.h"
#include "random.h"
#include "util.h"
#include "utilstrencodings.h"

#include <assert.h>

#include <boost/assign/list_of.hpp>
#include <limits>

#include "chainparamsseeds.h"

std::string CDNSSeedData::getHost(uint64_t requiredServiceBits) const {
    //use default host for non-filter-capable seeds or if we use the default service bits (NODE_NETWORK)
    if (!supportsServiceBitsFiltering || requiredServiceBits == NODE_NETWORK)
        return host;

    return strprintf("x%x.%s", requiredServiceBits, host);
}

static CBlock CreateGenesisBlock(const char* pszTimestamp, const CScript& genesisOutputScript, uint32_t nTime, uint32_t nNonce, uint32_t nBits, int32_t nVersion, const CAmount& genesisReward)
{
    CMutableTransaction txNew;
    txNew.nVersion = 1;
    txNew.vin.resize(1);
    txNew.vout.resize(1);
    txNew.vin[0].scriptSig = CScript() << 486604799 << CScriptNum(4) << std::vector<unsigned char>((const unsigned char*)pszTimestamp, (const unsigned char*)pszTimestamp + strlen(pszTimestamp));
    txNew.vout[0].nValue = genesisReward;
    txNew.vout[0].scriptPubKey = genesisOutputScript;

    CBlock genesis;
    genesis.vtx.push_back(txNew);
    genesis.hashPrevBlock.SetNull();
    genesis.nVersion = nVersion;
    genesis.nTime    = nTime;
    genesis.nBits    = nBits;
    genesis.nNonce   = nNonce;
    genesis.hashMerkleRoot = BlockMerkleRoot(genesis);
    return genesis;
}

/**
 * Build the genesis block. Note that the output of the genesis coinbase cannot
 * be spent as it did not originally exist in the database.
 *
 * CBlock(hash=00000ffd590b14, ver=1, hashPrevBlock=00000000000000, hashMerkleRoot=e0028e, nTime=1390095618, nBits=1e0ffff0, nNonce=28917698, vtx=1)
 *   CTransaction(hash=e0028e, ver=1, vin.size=1, vout.size=1, nLockTime=0)
 *     CTxIn(COutPoint(000000, -1), coinbase 04ffff001d01044c5957697265642030392f4a616e2f3230313420546865204772616e64204578706572696d656e7420476f6573204c6976653a204f76657273746f636b2e636f6d204973204e6f7720416363657074696e6720426974636f696e73)
 *     CTxOut(nValue=50.00000000, scriptPubKey=0xA9037BAC7050C479B121CF)
 *   vMerkleTree: e0028e
 */
static CBlock CreateGenesisBlock(uint32_t nTime, uint32_t nNonce, uint32_t nBits, int32_t nVersion, const CAmount& genesisReward)
{
    const char* pszTimestamp = "Blockchain can change humanity for good";
    const CScript genesisOutputScript = CScript() << ParseHex("04682170b57e85aeae3ee34f858112040a933f6c48402620be4db4796e26f7d11d481f6ad9f05c471f8414c7ad7e1a90562906cff8b8c8b159666fbc4ff5af6904") << OP_CHECKSIG;
    return CreateGenesisBlock(pszTimestamp, genesisOutputScript, nTime, nNonce, nBits, nVersion, genesisReward);
}

/**
 * Main network
 */

//! Convert the pnSeeds6 array into usable address objects.
static void convertSeed6(std::vector<CAddress>& vSeedsOut, const SeedSpec6* data, unsigned int count)
{
    // It'll only connect to one or two seed nodes because once it connects,
    // it'll get a pile of addresses with newer timestamps.
    // Seed nodes are given a random 'last seen time' of between one and two
    // weeks ago.
    const int64_t nOneWeek = 7 * 24 * 60 * 60;
    for (unsigned int i = 0; i < count; i++) {
        struct in6_addr ip;
        memcpy(&ip, data[i].addr, sizeof(ip));
        CAddress addr(CService(ip, data[i].port));
        addr.nTime = GetTime() - GetRand(nOneWeek) - nOneWeek;
        vSeedsOut.push_back(addr);
    }
}

//   What makes a good checkpoint block?
// + Is surrounded by blocks with reasonable timestamps
//   (no blocks before with a timestamp after, none after with
//    timestamp before)
// + Contains no strange transactions
static Checkpoints::MapCheckpoints mapCheckpoints =
    boost::assign::map_list_of
    (0, uint256("0x000009f854e700ab62642c7d3e94be65a1d8c112384f5edfb4b2b3fa3fecaef6"))
    (101, uint256("0x000009f56b8dcc1904ef14a92fb1c7c66d89f2f300d27856e15ed4b78d9fef24"))
    (235000, uint256("0x25961563bc9afae2b7ed3bc8dc61da40185bbe86096d687f746c632a885a1e01"))
    (435000, uint256("0x6133435a7be2ca1c81172b19febd7ccd7825a3c6f5fdf41cdb673d77a54437c3"))
    (1474750, uint256("2ef62243cc7ed03a111142ef0bb88cb34a92e9c4a42eec872def42461ad3be49"))
    (1722471, uint256("ffc8f35b3e7580c9ccd618c3028304751dcad0acb967d7e170a175b1f4415e51"))
    (1998808, uint256("5f7cca9c8a121558d002c0a0e70a624ab8f1065e03f66e161d924c412ef17d73"))
    (2011680, uint256("90f704de7f2cbe843d28644790612c5d6623966d14fd53069026a7faa7533442"));

    


static const Checkpoints::CCheckpointData data = {
    &mapCheckpoints,
    1672688550, // * UNIX timestamp of last checkpoint block
    4180359,          // * total number of transactions between genesis and last checkpoint
                //   (the tx=... number in the SetBestChain debug.log lines)
    4000        // * estimated number of transactions per day after checkpoint
};


static Checkpoints::MapCheckpoints mapCheckpointsTestnet =
    boost::assign::map_list_of
    (0, uint256S("0x000009c2139d4224dcf7e8c8bfd4199a6ab46f29645587d718a19c1bde7e76fc"));
static const Checkpoints::CCheckpointData dataTestnet = {
    &mapCheckpointsTestnet,
    0,
    0,
    0};

static Checkpoints::MapCheckpoints mapCheckpointsRegtest =
    boost::assign::map_list_of(0, uint256S("0x1fe08b7250122c738a62f3b96e2a415b5af999d6871a93d2d5edc372469a0723"));
static const Checkpoints::CCheckpointData dataRegtest = {
    &mapCheckpointsRegtest,
    0,
    0,
    0};

class CMainParams : public CChainParams
{
public:
    CMainParams()
    {
        networkID = CBaseChainParams::MAIN;
        strNetworkID = "main";

        genesis = CreateGenesisBlock(1522130562, 3706113, 0x1e0ffff0, 1, 120 * COIN);
        consensus.hashGenesisBlock = genesis.GetHash();
        assert(consensus.hashGenesisBlock == uint256("0x000009f854e700ab62642c7d3e94be65a1d8c112384f5edfb4b2b3fa3fecaef6"));
        assert(genesis.hashMerkleRoot == uint256("0xdda70dbacbeeb39750532e69dad0a0025c16e9bcc7ca412cf12a988d0020309d"));

        consensus.fPowAllowMinDifficultyBlocks = false;
        consensus.powLimit   = ~UINT256_ZERO >> 20;   // DIGIWAGE starting difficulty is 1 / 2^12
        consensus.posLimitV1 = ~UINT256_ZERO >> 24;
        consensus.posLimitV2 = ~UINT256_ZERO >> 20;
        consensus.nBudgetCycleBlocks = 43200;       // approx. 1 every 30 days
        consensus.nBudgetFeeConfirmations = 6;      // Number of confirmations for the finalization fee
        consensus.nCoinbaseMaturity = 100;
        consensus.nFutureTimeDriftPoW = 7200;
        consensus.nFutureTimeDriftPoS = 180;
        consensus.nMasternodeCountDrift = 20;       // num of MN we allow the see-saw payments to be off by
        consensus.nMaxMoneyOut = 120000000 * COIN;
        consensus.nPoolMaxTransactions = 3;
        consensus.nProposalEstablishmentTime = 60 * 60 * 24;    // must be at least a day old to make it into a budget
        consensus.nStakeMinAge = 60 * 60;
        consensus.nStakeMinDepth = 600;
        consensus.nTargetTimespan = 40 * 60;
        consensus.nTargetTimespanV2 = 30 * 60;
        consensus.nTargetSpacing = 1 * 60;
        consensus.nTimeSlotLength = 15;
        consensus.strObfuscationPoolDummyAddress = "DUHvTudiNB9wjZPJrUTJr4drQobwQk5xqV";

        // spork keys
        consensus.strSporkPubKey = "045fdc1d5796a4cc3ec7b93de854747f91ac8c44b150a37a45fe7b115e19463f902639ac385a7262423d5ac2e5fcea81a403525b25e56c6ff6d6020ff97b9bff57";
	
	/// height-based activations - // Actual figures noted after chain was fixed and moving.
        consensus.height_last_PoW = 1000;
        consensus.height_RHF = 1552000; //82e98476d3865d29dec0a9f75988413248856e774a3434a714a7f1e3b558ef81
        // TODO(release): set the mainnet stake-hardening activation height
        // before shipping. Must match digiwage_stake_hardening_height in v3.
        // Must equal digiwage_contract_height in the v3 code (mainnet): the
        // contract fork height. Set both to the same number for the release.
        consensus.height_start_StakeHardening = 4000000;
        consensus.height_last_ZC_AccumCheckpoint = INT_MAX;
        consensus.height_start_BIP65 = consensus.height_RHF;  // 3367b6142ecf62e6526c4b01abd19a3783a9144c20b72311c3e97708b86791b0 - block v5 (default)
        consensus.height_start_MessSignaturesV2 = consensus.height_RHF;  // TimeProtocolV2, Blocks V7 and newMessageSignatures
        consensus.height_start_StakeModifierNewSelection = 1551935; //initial stakemodifier will start few blocks before the stakemodifierv2 14425f092cec36beee5e163aa54995f520e00544f579af24281e13994c208edb
        consensus.height_start_StakeModifierV2 = 1551945; //block f131368ce97278f1ea56654703fd559ba0cfbf2a3ae5bcab09b4ad584ef0f07b
        consensus.height_start_TimeProtoV2 = consensus.height_RHF;;       // TimeProtocolV2, Blocks V7 and newMessageSignatures
        consensus.height_start_ZC = 1551955; // block v4 376b848ad5d83b15f04690520e1d6bf33cb7129e41a3d822b583a6818a6237b5
        consensus.height_start_ZC_PublicSpends = INT_MAX;
        consensus.height_start_ZC_SerialRangeCheck = INT_MAX;
        consensus.height_start_ZC_SerialsV2 = INT_MAX;
	
        // Zerocoin-related params
        consensus.ZC_Modulus = "d59f1d99dae2770f40fb82066b6f69bb0b3783113505ecf4d958a6021d7204a8612d7c824741ac69cbf426ba4056a0598f2683c54a72c9162821864da23add323b9af365c63d1c60af802a15c3961c4a23a0a4b8f8d0cd681faf9ff5f308a9d8348993a7f5e2560bdc4274aaa670878562ad8774c7fa15ec449385a7e3f2621b152e1f9978890cf02058d3f00d7ed1fc2fba76fe2b8358205dec3f0bd0b648b995f84b74e34ae77a2c134033075cf966b4339f028e039ce8200e279bd0169cf5994a4b135699280fa7be8f0328cfcaa1f7dc7cabe18ba0ec6f42e00792b3f128ec64fee8eb9306b871f6514946649d3fa2247c62ecd5050914570bb35b035fa80ef0995006790eb5ef2e383e7919b7e1aea89f59917c1a7adfdb1a73239c09e191cdde217c53ba0bf96ac9c265054aef811da8b51b1b3ea31d96f5d1ab9acf87363be80f42acf7353b3c4a5297eb3f5676f04b987a3144c5b04d1f6f3fdec243bab3fa2f463a1c50be50b49c156c421befad74c9b6f4367149163d3796355331";
        consensus.ZC_MaxPublicSpendsPerTx = 637;    // Assume about 220 bytes each input
        consensus.ZC_MaxSpendsPerTx = 7;            // Assume about 20kb each input
        consensus.ZC_MinMintConfirmations = 20;
        consensus.ZC_MinMintFee = 1 * CENT;
        consensus.ZC_MinStakeDepth = 200;
        consensus.ZC_TimeStart = 2526352132;        // October 17, 2017 4:30:00 AM

        /**
         * The message start string is designed to be unlikely to occur in normal data.
         * The characters are rarely used upper ASCII, not valid as UTF-8, and produce
         * a large 4-byte int at any alignment.
         */
        pchMessageStart[0] = 0xc1;
        pchMessageStart[1] = 0xf4;
        pchMessageStart[2] = 0xa7;
        pchMessageStart[3] = 0xd6;
        nDefaultPort = 46003;

        // Note that of those with the service bits flag, most only support a subset of possible options
        vSeeds.push_back(CDNSSeedData("158.101.29.112", "158.101.29.112"));
        vSeeds.push_back(CDNSSeedData("129.146.188.249", "129.146.188.249"));
        vSeeds.push_back(CDNSSeedData("95.179.132.217", "95.179.132.217"));

        base58Prefixes[PUBKEY_ADDRESS] = std::vector<unsigned char>(1, 30);
        base58Prefixes[SCRIPT_ADDRESS] = std::vector<unsigned char>(1, 90);
        base58Prefixes[STAKING_ADDRESS] = std::vector<unsigned char>(1, 63);     // starting with 'S'
        base58Prefixes[SECRET_KEY] = std::vector<unsigned char>(1, 89);
        base58Prefixes[EXT_PUBLIC_KEY] = boost::assign::list_of(0x02)(0x2D)(0x25)(0x33).convert_to_container<std::vector<unsigned char> >();
        base58Prefixes[EXT_SECRET_KEY] = boost::assign::list_of(0x02)(0x21)(0x31)(0x2B).convert_to_container<std::vector<unsigned char> >();
        // BIP44 coin type is from https://github.com/satoshilabs/slips/blob/master/slip-0044.md
        base58Prefixes[EXT_COIN_TYPE] = boost::assign::list_of(0x80)(0x00)(0x01)(0xbc).convert_to_container<std::vector<unsigned char> >();

        convertSeed6(vFixedSeeds, pnSeed6_main, ARRAYLEN(pnSeed6_main));
    }

    const Checkpoints::CCheckpointData& Checkpoints() const
    {
        return data;
    }

};
static CMainParams mainParams;

/**
 * Testnet (v3)
 */
class CTestNetParams : public CMainParams
{
public:
    CTestNetParams()
    {
        networkID = CBaseChainParams::TESTNET;
        strNetworkID = "test";

        // Testnet has its own genesis block (it used to share mainnet's).
        // Same construction as mainnet: version 1 header, Quark hash.
        const char* pszTimestamp = "DigiWage testnet 01 Dec 2026: v2 to v3 rehearsal";
        const CScript genesisOutputScript = CScript() << ParseHex("04682170b57e85aeae3ee34f858112040a933f6c48402620be4db4796e26f7d11d481f6ad9f05c471f8414c7ad7e1a90562906cff8b8c8b159666fbc4ff5af6904") << OP_CHECKSIG;
        genesis = CreateGenesisBlock(pszTimestamp, genesisOutputScript, 1796083200, 2570827, 0x1e0ffff0, 1, 120 * COIN);
        consensus.hashGenesisBlock = genesis.GetHash();
        assert(consensus.hashGenesisBlock == uint256("0x000009c2139d4224dcf7e8c8bfd4199a6ab46f29645587d718a19c1bde7e76fc"));
        assert(genesis.hashMerkleRoot == uint256("0xc00a544ecfaf042829c8fdf54ac6e319c29bafb40b3921d113294ac5acbcd1ed"));

        consensus.fPowAllowMinDifficultyBlocks = true;
        consensus.powLimit   = ~UINT256_ZERO >> 20;   // DIGIWAGE starting difficulty is 1 / 2^12
        consensus.posLimitV1 = ~UINT256_ZERO >> 24;
        consensus.posLimitV2 = ~UINT256_ZERO >> 20;
        consensus.nBudgetCycleBlocks = 144;         // approx 10 cycles per day
        consensus.nBudgetFeeConfirmations = 3;      // (only 8-blocks window for finalization on testnet)
        consensus.nCoinbaseMaturity = 10;       // was 15
        consensus.nFutureTimeDriftPoW = 7200;
        consensus.nFutureTimeDriftPoS = 180;
        consensus.nMasternodeCountDrift = 4;        // num of MN we allow the see-saw payments to be off by
        consensus.nMaxMoneyOut = 120000000 * COIN;
        consensus.nPoolMaxTransactions = 2;
        consensus.nProposalEstablishmentTime = 60 * 5;  // at least 5 min old to make it into a budget
        consensus.nStakeMinAge = 60 * 5;        // was 60 * 60
        consensus.nStakeMinDepth = 50;          // was 100
        consensus.nTargetTimespan = 30 * 60;    // was 1 * 60
        consensus.nTargetTimespanV2 = 15 * 60;  // was 1 * 60
        consensus.nTargetSpacing = 30;          // was 1 * 60
        consensus.nTimeSlotLength = 5;         // was 15
        consensus.strObfuscationPoolDummyAddress = "y57cqfGRkekRyDRNeJiLtYVEbvhXrNbmox";

        // spork keys
        consensus.strSporkPubKey = "045fdc1d5796a4cc3ec7b93de854747f91ac8c44b150a37a45fe7b115e19463f902639ac385a7262423d5ac2e5fcea81a403525b25e56c6ff6d6020ff97b9bff57";

        // height based activations
        consensus.height_last_PoW = 200;
        consensus.height_RHF = 350;
        // TODO(release): set the testnet stake-hardening activation height.
        // Must match digiwage_stake_hardening_height in v3.
        // Must equal digiwage_contract_height in the v3 code (testnet).
        consensus.height_start_StakeHardening = 10000;
        consensus.height_last_ZC_AccumCheckpoint = INT_MAX;;
        consensus.height_start_BIP65 = consensus.height_RHF;
        consensus.height_start_MessSignaturesV2 = consensus.height_RHF;      // TimeProtocolV2, Blocks V7 and newMessageSignatures
        consensus.height_start_StakeModifierNewSelection = 300;
        consensus.height_start_StakeModifierV2 = 320;
        consensus.height_start_TimeProtoV2 = consensus.height_RHF;           // TimeProtocolV2, Blocks V7 and newMessageSignatures
        consensus.height_start_ZC = 250;
        consensus.height_start_ZC_PublicSpends = INT_MAX;
        consensus.height_start_ZC_SerialRangeCheck = INT_MAX;
        consensus.height_start_ZC_SerialsV2 = INT_MAX;

        // Zerocoin-related params
        consensus.ZC_Modulus = "25195908475657893494027183240048398571429282126204032027777137836043662020707595556264018525880784"
                "4069182906412495150821892985591491761845028084891200728449926873928072877767359714183472702618963750149718246911"
                "6507761337985909570009733045974880842840179742910064245869181719511874612151517265463228221686998754918242243363"
                "7259085141865462043576798423387184774447920739934236584823824281198163815010674810451660377306056201619676256133"
                "8441436038339044149526344321901146575444541784240209246165157233507787077498171257724679629263863563732899121548"
                "31438167899885040445364023527381951378636564391212010397122822120720357";
        consensus.ZC_MaxPublicSpendsPerTx = 637;    // Assume about 220 bytes each input
        consensus.ZC_MaxSpendsPerTx = 7;            // Assume about 20kb each input
        consensus.ZC_MinMintConfirmations = 20;
        consensus.ZC_MinMintFee = 1 * CENT;
        consensus.ZC_MinStakeDepth = 200;
        consensus.ZC_TimeStart = 1501776000;

        /**
         * The message start string is designed to be unlikely to occur in normal data.
         * The characters are rarely used upper ASCII, not valid as UTF-8, and produce
         * a large 4-byte int at any alignment.
         */

        pchMessageStart[0] = 0x8c;
        pchMessageStart[1] = 0x2e;
        pchMessageStart[2] = 0x51;
        pchMessageStart[3] = 0xa7;
        nDefaultPort = 38003;
        vFixedSeeds.clear();
        vSeeds.clear();
        vSeeds.push_back(CDNSSeedData("194.163.172.250", "194.163.172.250"));
        vSeeds.push_back(CDNSSeedData("185.197.194.5", "185.197.194.5"));

        base58Prefixes[PUBKEY_ADDRESS] = std::vector<unsigned char>(1, 127); // Testnet DIGIWAGE addresses start with 't'
        base58Prefixes[SCRIPT_ADDRESS] = std::vector<unsigned char>(1, 125); // Testnet DIGIWAGE script addresses start with 's'
        base58Prefixes[STAKING_ADDRESS] = std::vector<unsigned char>(1, 73);     // starting with 'W'
        base58Prefixes[SECRET_KEY] = std::vector<unsigned char>(1, 247);     // Testnet private keys (compressed) start with 'd'
        // Testnet DIGIWAGE BIP32 pubkeys start with 'tdwp'
        base58Prefixes[EXT_PUBLIC_KEY] = boost::assign::list_of(0x04)(0x31)(0x99)(0xdf).convert_to_container<std::vector<unsigned char> >();
        // Testnet DIGIWAGE BIP32 prvkeys start with 'tdws'
        base58Prefixes[EXT_SECRET_KEY] = boost::assign::list_of(0x04)(0x31)(0x99)(0xf4).convert_to_container<std::vector<unsigned char> >();
        // Testnet DIGIWAGE BIP44 coin type is '1' (All coin's testnet default)
        nExtCoinType = 1;
    }

    /**
     * -testnet -paritynet: a private copy of testnet for local v2 -> v3
     * migration testing. Consensus rules, genesis and address formats stay
     * testnet's; network identity changes so it can never connect to the
     * real testnet, and the spork key and stake-hardening height can be set
     * locally. The v3 codebase has the same switch with identical defaults.
     */
    void ApplyParityNet()
    {
        pchMessageStart[0] = 0xd7;
        pchMessageStart[1] = 0x3a;
        pchMessageStart[2] = 0x91;
        pchMessageStart[3] = 0x5c;
        nDefaultPort = (int)GetArg("-parityport", 47003);
        vSeeds.clear();
        vFixedSeeds.clear();
        // Defaults to the well-known regtest spork key (see CRegTestParams).
        consensus.strSporkPubKey = GetArg("-paritysporkpubkey",
            "043969b1b0e6f327de37f297a015d37e2235eaaeeb3933deecd8162c075cee0207b13537618bde640879606001a8136091c62ec272dd0133424a178704e6e75bb7");
        consensus.height_start_StakeHardening = (int)GetArg("-parityhardeningheight", std::numeric_limits<int>::max());
    }

    const Checkpoints::CCheckpointData& Checkpoints() const
    {
        return dataTestnet;
    }
};
static CTestNetParams testNetParams;

/**
 * Regression test
 */
class CRegTestParams : public CTestNetParams
{
public:
    CRegTestParams()
    {
        networkID = CBaseChainParams::REGTEST;
        strNetworkID = "regtest";

        genesis = CreateGenesisBlock(1454124731, 1, 0x207fffff, 1, 250 * COIN);
        consensus.hashGenesisBlock = genesis.GetHash();
        assert(consensus.hashGenesisBlock == uint256("0x1fe08b7250122c738a62f3b96e2a415b5af999d6871a93d2d5edc372469a0723"));
        assert(genesis.hashMerkleRoot == uint256("0x5230a4839be8b5bd803183978f5e62e04cfffcbdb2d580c5cb859e156f10ff4f"));

        consensus.fPowAllowMinDifficultyBlocks = true;
        consensus.powLimit   = ~UINT256_ZERO >> 1;   // DIGIWAGE starting difficulty is 1 / 2^12
        consensus.posLimitV1 = ~UINT256_ZERO >> 24;
        consensus.posLimitV2 = ~UINT256_ZERO >> 20;
        consensus.nBudgetCycleBlocks = 144;         // approx 10 cycles per day
        consensus.nBudgetFeeConfirmations = 3;      // (only 8-blocks window for finalization on regtest)
        consensus.nCoinbaseMaturity = 10;
        consensus.nFutureTimeDriftPoW = 7200;
        consensus.nFutureTimeDriftPoS = 180;
        consensus.nMasternodeCountDrift = 4;        // num of MN we allow the see-saw payments to be off by
        consensus.nMaxMoneyOut = 120000000 * COIN;
        consensus.nPoolMaxTransactions = 2;
        consensus.nProposalEstablishmentTime = 60 * 5;  // at least 5 min old to make it into a budget
        consensus.nStakeMinAge = 60 * 5;
        consensus.nStakeMinDepth = 50;
        consensus.nTargetTimespan = 30 * 60;
        consensus.nTargetTimespanV2 = 15 * 60;
        consensus.nTargetSpacing = 30;
        consensus.nTimeSlotLength = 5;
        consensus.strObfuscationPoolDummyAddress = "y57cqfGRkekRyDRNeJiLtYVEbvhXrNbmox";

        /* Spork Key for RegTest:
        WIF private key: 932HEevBSujW2ud7RfB1YF91AFygbBRQj3de3LyaCRqNzKKgWXi
        private key hex: bd4960dcbd9e7f2223f24e7164ecb6f1fe96fc3a416f5d3a830ba5720c84b8ca
        Address: yCvUVd72w7xpimf981m114FSFbmAmne7j9
        */
        consensus.strSporkPubKey = "043969b1b0e6f327de37f297a015d37e2235eaaeeb3933deecd8162c075cee0207b13537618bde640879606001a8136091c62ec272dd0133424a178704e6e75bb7";

        // height based activations
        consensus.height_RHF = 350;
        consensus.height_last_PoW = 200;
        consensus.height_last_ZC_AccumCheckpoint = INT_MAX;     // no checkpoints on regtest
        consensus.height_start_BIP65 = consensus.height_RHF;              // Not defined for regtest. Inherit TestNet value.
        consensus.height_start_MessSignaturesV2 = consensus.height_RHF;
        consensus.height_start_StakeModifierNewSelection = 300;
        consensus.height_start_StakeModifierV2 = 320;       // start with modifier V2 on regtest
        consensus.height_start_TimeProtoV2 = consensus.height_RHF;
        consensus.height_start_ZC = 250;
        consensus.height_start_ZC_PublicSpends = INT_MAX;
        consensus.height_start_ZC_SerialRangeCheck = INT_MAX;
        consensus.height_start_ZC_SerialsV2 = INT_MAX;

        // Zerocoin-related params
        // Inherit the legacy testnet Zerocoin modulus.
        consensus.ZC_MaxPublicSpendsPerTx = 637;    // Assume about 220 bytes each input
        consensus.ZC_MaxSpendsPerTx = 7;            // Assume about 20kb each input
        consensus.ZC_MinMintConfirmations = 20;
        consensus.ZC_MinMintFee = 1 * CENT;
        consensus.ZC_MinStakeDepth = 200;
        consensus.ZC_TimeStart = 1501776000;                 // not implemented on regtest


        /**
         * The message start string is designed to be unlikely to occur in normal data.
         * The characters are rarely used upper ASCII, not valid as UTF-8, and produce
         * a large 4-byte int at any alignment.
         */

        pchMessageStart[0] = 0xa1;
        pchMessageStart[1] = 0xcf;
        pchMessageStart[2] = 0x7e;
        pchMessageStart[3] = 0xac;
        nDefaultPort = 51476;

        vFixedSeeds.clear(); //! Testnet mode doesn't have any fixed seeds.
        vSeeds.clear();      //! Testnet mode doesn't have any DNS seeds.
    }

    const Checkpoints::CCheckpointData& Checkpoints() const
    {
        return dataRegtest;
    }
};
static CRegTestParams regTestParams;

static CChainParams* pCurrentParams = 0;

const CChainParams& Params()
{
    assert(pCurrentParams);
    return *pCurrentParams;
}

CChainParams& Params(CBaseChainParams::Network network)
{
    switch (network) {
    case CBaseChainParams::MAIN:
        return mainParams;
    case CBaseChainParams::TESTNET:
        return testNetParams;
    case CBaseChainParams::REGTEST:
        return regTestParams;
    default:
        assert(false && "Unimplemented network");
        return mainParams;
    }
}

void SelectParams(CBaseChainParams::Network network)
{
    SelectBaseParams(network);
    pCurrentParams = &Params(network);
}

bool SelectParamsFromCommandLine()
{
    CBaseChainParams::Network network = NetworkIdFromCommandLine();
    if (network == CBaseChainParams::MAX_NETWORK_TYPES)
        return false;

    SelectParams(network);
    if (GetBoolArg("-paritynet", false)) {
        if (network != CBaseChainParams::TESTNET)
            throw std::runtime_error("-paritynet requires -testnet");
        testNetParams.ApplyParityNet();
    }
    return true;
}
