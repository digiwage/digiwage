#ifndef BITCOIN_WALLET_RPC_ADDRESSES_H
#define BITCOIN_WALLET_RPC_ADDRESSES_H

#include <script/standard.h>
#include <univalue.h>

namespace wallet {
class CWallet;

UniValue DescribeWalletAddress(const CWallet& wallet, const CTxDestination& dest);
} //  namespace wallet

#endif // BITCOIN_WALLET_RPC_ADDRESSES_H
