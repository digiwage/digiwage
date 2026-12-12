// Copyright (c) 2014 The Bitcoin Core developers
// Copyright (c) 2014-2015 The Dash developers
// Copyright (c) 2015-2017 The DIGIWAGE developers
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "primitives/transaction.h"
#include "main.h"
#include "test_digiwage.h"

#include <boost/test/unit_test.hpp>

BOOST_FIXTURE_TEST_SUITE(main_tests, TestingSetup)

BOOST_AUTO_TEST_CASE(subsidy_limit_test)
{
    // Height zero is the initial PHILS swap allocation. The following
    // boundaries specify the DigiWage emission schedule in base units.
    BOOST_CHECK_EQUAL(GetBlockValue(0), 27179800 * COIN);
    const struct {
        int firstHeight;
        int lastHeight;
        CAmount subsidy;
    } phases[] = {
        {1, 86399, 120 * COIN},
        {86400, 259199, 60 * COIN},
        {259200, 431999, 30 * COIN},
        {432000, 604799, 15 * COIN},
        {604800, 604801, 15 * COIN / 2},
    };
    for (const auto& phase : phases) {
        for (int height = phase.firstHeight; height <= phase.lastHeight; ++height) {
            const CAmount subsidy = GetBlockValue(height);
            BOOST_REQUIRE_MESSAGE(subsidy == phase.subsidy, "Incorrect subsidy at height " << height);
            BOOST_REQUIRE(Params().GetConsensus().MoneyRange(subsidy));
        }
    }

    // Block connection prices each reward by its parent's height.
    CAmount powSupply = 0;
    for (int height = 0; height < Params().GetConsensus().height_last_PoW; ++height)
        powSupply += GetBlockValue(height);
    BOOST_CHECK_EQUAL(powSupply, 27299680 * COIN);
}

BOOST_AUTO_TEST_SUITE_END()
