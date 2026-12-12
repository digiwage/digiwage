// Copyright (c) 2011-2013 The Bitcoin Core developers
// Copyright (c) 2017-2019 The DIGIWAGE developers
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#define BOOST_TEST_MODULE Digiwage Test Suite

#include "test_digiwage.h"

#include "main.h"
#include "noui.h"
#include "validationinterface.h"
#include "random.h"
#include "txdb.h"
#include "guiinterface.h"
#include "util.h"
#ifdef ENABLE_WALLET
#include "wallet/db.h"
#include "wallet/wallet.h"
#endif

#include <boost/test/unit_test.hpp>

#include <stdexcept>

CClientUIInterface uiInterface;
CWallet* pwalletMain;

uint256 insecure_rand_seed = GetRandHash();
FastRandomContext insecure_rand_ctx(insecure_rand_seed);

BasicTestingSetup::BasicTestingSetup()
{
        // Match application startup; initialize Winsock once per test process.
        static const bool networkingInitialized = SetupNetworking();
        BOOST_REQUIRE_MESSAGE(networkingInitialized, "Unable to initialize test networking");
        RandomInit();
        ECC_Start();
        SetupEnvironment();
        fPrintToDebugLog = false; // don't want to write to debug.log file
        if (uiInterface.ThreadSafeMessageBox.empty())
            noui_connect();
        fCheckBlockIndex = true;
        SelectParams(CBaseChainParams::MAIN);
}
BasicTestingSetup::~BasicTestingSetup()
{
        ECC_Stop();
}

TestingSetup::TestingSetup() : pcoinsdbview(nullptr)
{
    try {
        pathTemp = GetTempPath() / ("test_digiwage_" + boost::filesystem::unique_path().string());
        boost::filesystem::create_directories(pathTemp);
        mapArgs["-datadir"] = pathTemp.string();
        ClearDatadirCache();
#ifdef ENABLE_WALLET
        bitdb.MakeMock();
#endif
        pblocktree = new CBlockTreeDB(1 << 20, true);
        pcoinsdbview = new CCoinsViewDB(1 << 23, true);
        pcoinsTip = new CCoinsViewCache(pcoinsdbview);
        BOOST_REQUIRE_MESSAGE(InitBlockIndex(), "Unable to initialize the test block index");
        CValidationState state;
        BOOST_REQUIRE_MESSAGE(ActivateBestChain(state), state.GetRejectReason());
        BOOST_REQUIRE(chainActive.Tip() != nullptr);
#ifdef ENABLE_WALLET
        bool firstRun;
        pwalletMain = new CWallet("wallet.dat");
        BOOST_REQUIRE(pwalletMain->LoadWallet(firstRun) == DB_LOAD_OK);
        RegisterValidationInterface(pwalletMain);
#endif
        nScriptCheckThreads = 3;
        for (int i = 0; i < nScriptCheckThreads - 1; ++i)
            threadGroup.create_thread(&ThreadScriptCheck);
        RegisterNodeSignals(GetNodeSignals());
    } catch (...) {
        Cleanup();
        throw;
    }
}

TestingSetup::~TestingSetup()
{
    Cleanup();
}

void TestingSetup::Cleanup()
{
    UnregisterNodeSignals(GetNodeSignals());
    threadGroup.interrupt_all();
    threadGroup.join_all();
    // Each fixture owns all callbacks in this process. Clear them before
    // destroying the wallet, as the application does at shutdown.
    UnregisterAllValidationInterfaces();
#ifdef ENABLE_WALLET
    delete pwalletMain;
    pwalletMain = nullptr;
#endif
    UnloadBlockIndex();
    delete pcoinsTip;
    pcoinsTip = nullptr;
    delete pcoinsdbview;
    delete pblocktree;
    pblocktree = nullptr;
#ifdef ENABLE_WALLET
    bitdb.Flush(true);
    bitdb.Reset();
#endif
    SetMockTime(0);
    mapArgs.erase("-datadir");
    ClearDatadirCache();
    if (!pathTemp.empty())
        boost::filesystem::remove_all(pathTemp);
}

[[noreturn]] void Shutdown(void* parg)
{
    throw std::runtime_error("Unexpected shutdown during unit test");
}

[[noreturn]] void StartShutdown()
{
    throw std::runtime_error("Unexpected shutdown during unit test");
}

bool ShutdownRequested()
{
  return false;
}
