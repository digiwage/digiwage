// Copyright (c) 2026 The DigiWage developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <rpc/client.h>

#include <boost/test/unit_test.hpp>

#include <string>
#include <vector>

BOOST_AUTO_TEST_SUITE(wrc20_rpc_conversion_tests)

BOOST_AUTO_TEST_CASE(token_cli_conversion)
{
    struct Conversion {
        const char* suffix;
        unsigned int index;
        const char* name;
        const char* value;
        bool boolean;
    };
    const Conversion conversions[] = {
        {"listtransactions", 2, "fromblock", "0", false},
        {"listtransactions", 3, "minconf", "6", false},
        {"approve", 4, "gaslimit", "250000", false},
        {"approve", 5, "gasprice", "0.00000040", false},
        {"approve", 6, "checkoutputs", "true", true},
        {"transfer", 4, "gaslimit", "250000", false},
        {"transfer", 5, "gasprice", "0.00000040", false},
        {"transfer", 6, "checkoutputs", "true", true},
        {"transferfrom", 5, "gaslimit", "250000", false},
        {"transferfrom", 6, "gasprice", "0.00000040", false},
        {"transferfrom", 7, "checkoutputs", "true", true},
        {"burn", 3, "gaslimit", "250000", false},
        {"burn", 4, "gasprice", "0.00000040", false},
        {"burn", 5, "checkoutputs", "true", true},
        {"burnfrom", 4, "gaslimit", "250000", false},
        {"burnfrom", 5, "gasprice", "0.00000040", false},
        {"burnfrom", 6, "checkoutputs", "true", true},
    };
    for (const auto& entry : conversions) {
        const std::string method = std::string{"wrc20"} + entry.suffix;
        std::vector<std::string> args(entry.index + 1, "0.1");
        args[entry.index] = entry.value;
        const UniValue positional = RPCConvertValues(method, args);
        const UniValue named = RPCConvertNamedValues(method, {std::string{entry.name} + "=" + entry.value});
        const UniValue& p = positional[entry.index];
        const UniValue& n = named[entry.name];
        if (entry.boolean) {
            BOOST_CHECK(p.isBool());
            BOOST_CHECK(n.isBool());
        } else {
            BOOST_CHECK(p.isNum());
            BOOST_CHECK(n.isNum());
        }
        BOOST_CHECK_EQUAL(p.write(), entry.value);
        BOOST_CHECK_EQUAL(n.write(), entry.value);
    }
    // Token quantities are decimal strings, not JSON floating-point numbers.
    const auto amount = RPCConvertValues("wrc20transfer", {"contract", "from", "to", "0.12345678"});
    BOOST_CHECK(amount[3].isStr());
    BOOST_CHECK_EQUAL(amount[3].get_str(), "0.12345678");
    const auto named_amount = RPCConvertNamedValues("wrc20transfer", {"amount=0.12345678"});
    BOOST_CHECK(named_amount["amount"].isStr());
    BOOST_CHECK_EQUAL(named_amount["amount"].get_str(), "0.12345678");
}

BOOST_AUTO_TEST_SUITE_END()
