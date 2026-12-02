DigiWage Core
=============

DigiWage (WAGE) is a proof-of-stake cryptocurrency for paying people for
their work. The network has been running since 2018. DigiWage Core v3 adds
an Ethereum-compatible virtual machine (EVM) to the existing UTXO chain, so
that freelance payments can be held and released by smart contracts instead
of by a middleman.

This repository contains DigiWage Core: the full node (`digiwaged`), the
command-line client (`digiwage-cli`) and the desktop wallet (`digiwage-qt`).

> **Status:** v3 is in development and has not been released. Mainnet nodes
> should keep running the current v2 release until a v3 release is published
> on the [releases page](https://github.com/digiwage/digiwage/releases).
> Upgrade notes: [doc/digiwage-v3-upgrade.md](doc/digiwage-v3-upgrade.md).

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

Planned on top of v3: escrow contracts that hold a client's payment and
release it to the freelancer when the work is accepted.

Network at a glance
-------------------

|                       | Mainnet              | Testnet               | Regtest                |
|-----------------------|----------------------|-----------------------|------------------------|
| Ticker                | WAGE                 | WAGE (no value)       | WAGE (local)           |
| Consensus             | Proof of stake       | Proof of stake        | Proof of stake         |
| P2P port              | 46003                | 37003                 | 23888                  |
| RPC port              | 46002                | 37002                 | 13889                  |
| Addresses             | `D...`, `dw1...`     | `t...`, `tdw1...`     | `rgtd1...`             |
| EVM chain ID          | 46003                | 46103                 | 46203                  |

Mainnet targets one block every 60 seconds. From the v3 fork the block
reward halves every 985,500 blocks (about 1.9 years). Delegated (offline) staking is switched off on mainnet at launch.

Using DigiWage Core
-------------------

Download a release from the
[releases page](https://github.com/digiwage/digiwage/releases), or build it
yourself (below). Then start the desktop wallet:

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

- Source code and releases: https://github.com/digiwage/digiwage
- Block explorer: https://explorer.digiwage.org
- Decentralized freelancing: https://coin.digiwage.org
- Website: https://digiwage.org

License
-------

DigiWage Core is released under the MIT license; see [COPYING](COPYING).
It builds on Bitcoin Core and Qtum Core, and on earlier proof-of-stake work
by the Dash, PPCoin, NovaCoin and BlackCoin developers. The full list of
copyright holders is in [COPYING](COPYING).
