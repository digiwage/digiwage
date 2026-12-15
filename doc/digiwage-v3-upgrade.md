# Upgrading from DigiWage v2 to v3

This guide is for wallet users, stakers, pool operators and exchanges moving from a
DigiWage v2 wallet to v3. v3 must be running before the network reaches the v3 fork
height. A v2 node rejects the fork block and stays on a separate chain that the
rest of the network does not follow; coins received there are not on the real chain.

## Before you start

1. **Back up `wallet.dat`.** Copy it somewhere safe. Treat the upgrade as one-way:
   once v3 has opened the wallet, keep using v3.
2. Write down where your data folder is. Both versions use the same default folder:
   - Linux: `~/.digiwage`
   - Windows: `%APPDATA%\DigiWage`
   - macOS: `~/Library/Application Support/DigiWage`

## Upgrading in place (same data folder)

1. Stop v2 completely.
2. Install and start v3. It reads the same data folder.
3. v3 cannot use v2's block database, so on first start it reports
   "Error loading block database". In the wallet, answer **Yes** to rebuild it.
   On the command line start once with `-reindex`.
4. The rebuild replays the blocks already on disk, then syncs the rest from the
   network. Your `wallet.dat` opens automatically as the default wallet.

Files from v2 that v3 does not use (`masternode.conf`, `budget.dat`, `mncache.dat`,
`mnpayments.dat`, `zerocoin/`, `sporks/`) are ignored and can be deleted later.

## Upgrading into a new data folder

Copy only `wallet.dat` into `<new folder>/wallets/<name>/wallet.dat` and load it
with `loadwallet <name>` (or File → Open Wallet). The chain syncs from the network.

## Cold staking

- **Owners:** coins you cold-staked in v2 appear in your v3 balance as normal,
  spendable coins. You can send them as usual.
- **Cold staking ends at the v3 fork.** v3 does not stake cold-stake coins, for
  owners or stakers. To keep earning, owners should send their cold-staked coins to
  an address of their own wallet and stake them directly.
- **Stakers:** coins delegated to you are not yours and do not appear in your balance.

## Converting to a descriptor wallet

v2 wallets load in v3 as legacy wallets and work fully as they are. `migratewallet`
is refused for wallets that took part in cold staking, because descriptor wallets
cannot describe cold-stake scripts. To convert such a wallet, create a new
descriptor wallet and send all funds to it.

## Signed messages

Messages signed in v2 still verify in v3. New signatures from v3 use the prefix
`DigiWage Signed Message:\n`; tools that verify signatures should accept both this
and the v2 prefix `DarkNet Signed Message:\n`.

## Other changes visible to users

- Amounts are shown in **WAGE** (also `mWAGE`, `µWAGE`).
- Delegated (offline) staking and super staking are not enabled on mainnet, so
  their pages are hidden and the related RPCs return an error.
- Hardware-wallet (Ledger) options are hidden on mainnet until a DigiWage app exists.
- The update check runs in the background and only links to
  https://github.com/digiwage/digiwage/releases.

## SegWit, Taproot and timelocks

SegWit (`dw1q...` addresses), Taproot (`dw1p...`) and relative timelocks (CSV,
`OP_CHECKSEQUENCEVERIFY`) activate together at the fork height.

- **Before the fork the wallet only uses legacy addresses.** It refuses to create
  SegWit or Taproot addresses and refuses to send to them, and nodes do not relay
  transactions that create such outputs: until activation, coins sent to them
  could be taken by anyone.
- **Only legacy addresses stake.** Coins on SegWit or Taproot addresses keep their
  value but do not count towards staking. The wallet keeps legacy addresses as its
  default for receiving and change.

## For exchanges and services

- Addresses, amounts and confirmations behave as in v2. RPC help examples now use
  DigiWage addresses.
- Smart contracts and tokens become available at the fork height.
- Do not hand out SegWit or Taproot deposit addresses before the fork height.
  After it, keep staking balances on legacy addresses.
- Token RPCs are named `wrc20*` (`wrc20transfer`, `wrc20balanceof`,
  `wrc20listtransactions`, ...). WRC20 tokens use the standard ERC-20 contract
  interface (`transfer`, `balanceOf`, `approve`, ...), so existing token
  contracts and compatible ERC-20 tools work unchanged. DigiWage RPC integrations
  must use `wrc20*`; the previous token RPC prefixes are no longer supported.
- Upgrade before the fork height. Do not credit deposits seen only by a v2 node
  after the fork: it is on a separate chain.
