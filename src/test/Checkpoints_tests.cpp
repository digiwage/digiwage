// Copyright (c) 2011-2013 The Bitcoin Core developers
// Copyright (c) 2017-2019 The DIGIWAGE developers
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

//
// Unit tests for block-chain checkpoints
//

#include "checkpoints.h"

#include "uint256.h"
#include "test_digiwage.h"

#include <boost/test/unit_test.hpp>


BOOST_FIXTURE_TEST_SUITE(Checkpoints_tests, BasicTestingSetup)

BOOST_AUTO_TEST_CASE(sanity)
{
    uint256 p235000 = uint256S("0x25961563bc9afae2b7ed3bc8dc61da40185bbe86096d687f746c632a885a1e01");
    uint256 p435000 = uint256S("0x6133435a7be2ca1c81172b19febd7ccd7825a3c6f5fdf41cdb673d77a54437c3");
    BOOST_CHECK(Checkpoints::CheckBlock(235000, p235000));
    BOOST_CHECK(Checkpoints::CheckBlock(435000, p435000));


    // Wrong hashes at checkpoints should fail:
    BOOST_CHECK(!Checkpoints::CheckBlock(235000, p435000));
    BOOST_CHECK(!Checkpoints::CheckBlock(435000, p235000));

    // ... but any hash not at a checkpoint should succeed:
    BOOST_CHECK(Checkpoints::CheckBlock(235000+1, p435000));
    BOOST_CHECK(Checkpoints::CheckBlock(435000+1, p235000));

    BOOST_CHECK(Checkpoints::GetTotalBlocksEstimate() >= 435000);
}

BOOST_AUTO_TEST_SUITE_END()
