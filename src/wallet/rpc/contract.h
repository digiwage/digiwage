#ifndef BITCOIN_WALLET_RPC_CONTRACT_H
#define BITCOIN_WALLET_RPC_CONTRACT_H

#include <span.h>

class CRPCCommand;

namespace wallet {
Span<const CRPCCommand> GetContractRPCCommands();
} // namespace wallet

#endif // BITCOIN_WALLET_RPC_CONTRACT_H
