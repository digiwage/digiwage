DigiWage Core
=============

DigiWage (WAGE) is a proof-of-stake cryptocurrency for paying people for
their work. The network has been running since 2018. DigiWage Core v3 adds
an Ethereum-compatible virtual machine (EVM) to the existing UTXO chain, so
that freelance payments can be held and released by smart contracts instead
of by a middleman.

This repository contains DigiWage Core: the full node (`digiwaged`), the
command-line client (`digiwage-cli`) and the desktop wallet (`digiwage-qt`).

> **Status:** v3 is live on mainnet. The v3 rules took effect at block
> 3,580,000, so every mainnet node and wallet must run v3.0.1 or newer; v2
> nodes are no longer on the main chain. Download the
> [latest release](https://github.com/digiwage/digiwage/releases/tag/v3.0.1)
> and see [doc/digiwage-v3-upgrade.md](doc/digiwage-v3-upgrade.md) for how to
> upgrade. Wallet files from v2 load unchanged.

What v3 adds
------------

- **Smart contracts.** EVM bytecode runs on the UTXO chain, so contracts
  compiled with the standard Solidity tools can be deployed unchanged.
  Contracts become available at the v3 fork height.
- **WRC20 tokens.** Tokens use the standard ERC-20 contract interface
  (`transfer`, `balanceOf`, `approve`, ...). The node and wallet can read,
  send and track them (`wrc20*` RPCs and the Tokens page).
- **SegWit and Taproot** addresses, activated at the fork.
- **The same chain and the same coins.** v3 validates the full v2 history.
  Wallets, addresses and signed messages from v2 keep working.

Built on top of v3: [FreelanceHub](https://digiwage.org/freelancehub/),
escrow contracts that hold a client's payment and release it to the
freelancer when the work is accepted. It is running on the public testnet
at https://freelance-testnet.digiwage.org.

Network at a glance
-------------------

|                       | Mainnet              | Testnet               | Regtest                |
|-----------------------|----------------------|-----------------------|------------------------|
| Ticker                | WAGE                 | WAGE (no value)       | WAGE (local)           |
| Consensus             | Proof of stake       | Proof of stake        | Proof of stake         |
| P2P port              | 46003                | 38003                 | 23888                  |
| RPC port              | 46002                | 38002                 | 13889                  |
| Addresses             | `D...`, `dw1...`     | `t...`, `tdw1...`     | `rgtd1...`             |
| EVM chain ID          | 46003                | 46103                 | 46203                  |

Mainnet targets one block every 60 seconds. The block reward is 7.5 WAGE
and, counting from the v3 fork at block 3,580,000, halves every 985,500
blocks (about 1.9 years). Staked coins mature after 100 blocks. Delegated
(offline) staking is switched off on mainnet.

Using DigiWage Core
-------------------

Download the build for your system from the
[v3.0.1 release](https://github.com/digiwage/digiwage/releases/tag/v3.0.1),
or build it yourself (below):

| System                | File                                                |
|-----------------------|-----------------------------------------------------|
| Windows (64-bit)      | `digiwage-3.0.1-x86_64-w64-mingw32.zip`             |
| macOS (Apple Silicon) | `digiwage-3.0.1-arm64-apple-darwin.dmg`             |
| macOS (Intel)         | `digiwage-3.0.1-x86_64-apple-darwin.dmg`            |
| Linux (x86_64)        | `digiwage-3.0.1-x86_64-pc-linux-gnu.tar.gz`         |
| Linux (ARM64)         | `digiwage-3.0.1-aarch64-linux-gnu.tar.gz`           |

Check your download against
[SHA256SUMS.txt](https://github.com/digiwage/digiwage/releases/download/v3.0.1/SHA256SUMS.txt).
macOS `.tar.gz` builds are also on the release page.

Then start the desktop wallet:

    digiwage-qt

or run a node and talk to it from the command line:

    digiwaged -daemon
    digiwage-cli getblockchaininfo
    digiwage-cli help

The data directory is `~/.digiwage` on Linux (see [doc/files.md](doc/files.md)
for other systems) and settings go in `digiwage.conf` there.

Smart contracts from the command line
-------------------------------------

    # Deploy compiled contract bytecode
    digiwage-cli createcontract <bytecode>

    # Read from a contract without sending a transaction
    digiwage-cli callcontract <contract address> <ABI-encoded call data>

    # Send a transaction to a contract
    digiwage-cli sendtocontract <contract address> <ABI-encoded call data>

    # Inspect the result of a contract transaction
    digiwage-cli gettransactionreceipt <txid>

    # Work with WRC20 tokens
    digiwage-cli wrc20balanceof <token contract> <address>
    digiwage-cli wrc20transfer <token contract> <from address> <to address> <amount>

Run `digiwage-cli help <command>` for the full arguments of each command.
Contracts can also be written, compiled and deployed in the browser with the
[contract IDE](https://explorer.digiwage.org/ide), and verified on the
[explorer](https://explorer.digiwage.org/verify-contract). The developer
guides are at https://digiwage.org/developers/.

Things to know when writing contracts:

- Contracts can only send coins to, or receive them from, ordinary
  pay-to-pubkeyhash addresses (`D...` on mainnet).
- A contract cannot be created with coins attached. Create it first, then
  send it coins in a separate transaction.
- Sending coins to a contract always executes the contract.

Building from source
--------------------

Quick start on Ubuntu or Debian:

    sudo apt-get install build-essential libtool autotools-dev automake pkg-config \
        bsdmainutils python3 libgmp3-dev libevent-dev libboost-dev libsqlite3-dev

    # Optional, for the desktop wallet
    sudo apt-get install libqt5gui5 libqt5core5a libqt5dbus5 qttools5-dev \
        qttools5-dev-tools libqrencode-dev

    git clone --recursive https://github.com/digiwage/digiwage.git
    cd digiwage
    ./autogen.sh
    ./configure
    make -j"$(nproc)"

The binaries are written to `src/` (`src/digiwaged`, `src/digiwage-cli`) and
`src/qt/digiwage-qt`. `--recursive` is required: the EVM implementation is
a submodule ([digiwage-evmone](https://github.com/digiwage/digiwage-evmone)).

Platform guides: [Linux](doc/build-unix.md), [macOS](doc/build-osx.md),
[Windows](doc/build-windows.md), [FreeBSD](doc/build-freebsd.md),
[OpenBSD](doc/build-openbsd.md), [NetBSD](doc/build-netbsd.md).

Testing
-------

Unit tests:

    make check

Functional tests (Python 3):

    test/functional/test_runner.py

For a private test network, start the node with `-regtest`. Please test
changes on regtest or testnet, never against mainnet funds.

Public testnet
--------------

Start the node with `-testnet` (data goes in the `testnet2` folder). Test
coins have no value.

- Testnet explorer: https://testnet2.digiwage.org
- Faucet: https://faucet2.digiwage.org
- Web wallet: https://testnet-wallet.digiwage.org
- FreelanceHub: https://freelance-testnet.digiwage.org
- Guide: https://digiwage.org/developers/testnet/

Contributing
------------

Bug reports and pull requests are welcome at
[github.com/digiwage/digiwage](https://github.com/digiwage/digiwage).
See [CONTRIBUTING.md](CONTRIBUTING.md) for the workflow and
[doc/developer-notes.md](doc/developer-notes.md) for coding conventions.
Please report security issues privately as described in
[SECURITY.md](SECURITY.md) rather than in a public issue.

Links
-----

- Website: https://digiwage.org
- Source code and releases: https://github.com/digiwage/digiwage
- Block explorer: https://explorer.digiwage.org
- Contract IDE: https://explorer.digiwage.org/ide
- Developer docs: https://digiwage.org/developers/
- Staking guide: https://digiwage.org/staking/
- Upgrading to v3: https://digiwage.org/upgrade/
- Discord: https://discord.gg/822ezXx
- X: https://x.com/digiwage

License
-------

DigiWage Core is released under the MIT license; see [COPYING](COPYING).
It builds on Bitcoin Core and Qtum Core, and on earlier proof-of-stake work
by the Dash, PPCoin, NovaCoin and BlackCoin developers. The full list of
copyright holders is in [COPYING](COPYING).
