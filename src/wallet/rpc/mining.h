#ifndef BITCOIN_WALLET_RPC_MINING_H
#define BITCOIN_WALLET_RPC_MINING_H

#include <span.h>

class CRPCCommand;

namespace wallet {
Span<const CRPCCommand> GetMiningRPCCommands();
} // namespace wallet

#endif // BITCOIN_WALLET_RPC_MINING_H
