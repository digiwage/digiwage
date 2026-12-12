#!/usr/bin/env python3
# Copyright (c) 2016-2017 The Bitcoin Core developers
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.
"""Test the dumpwallet RPC."""

import os

from test_framework.test_framework import DigiwageTestFramework
from test_framework.util import (assert_equal, assert_raises_rpc_error)


def read_dump(file_name):
    """Read address, key type, and HD path without retaining private keys."""
    records = {}
    master_pubkey = None
    with open(file_name, encoding='utf8') as inputfile:
        for line in inputfile:
            if line.startswith("# extended public masterkey: "):
                master_pubkey = line.split(": ", 1)[1].strip()
            if line.startswith("#") or not line.strip():
                continue
            key_fields, comment = line.split(" # ", 1)
            keytype = key_fields.split()[2]
            metadata = dict(field.split("=", 1) for field in comment.split())
            addr = metadata['addr']
            assert addr not in records
            records[addr] = (keytype, metadata['hdkeypath'])
    assert master_pubkey
    return records, master_pubkey


class WalletDumpTest(DigiwageTestFramework):
    def set_test_params(self):
        self.num_nodes = 1
        self.setup_clean_chain = True
        # Public BIP39 test vector, never a production wallet seed.
        mnemonic = 'abandon abandon abandon abandon abandon abandon abandon abandon abandon abandon abandon about'
        self.extra_args = [["-keypool=90", "-usehd=1", "-mnemonic=" + mnemonic]]

    def setup_network(self, split=False):
        # Use 1 minute timeout because the initial getnewaddress RPC can take
        # longer than the default 30 seconds due to an expensive
        # CWallet::TopUpKeyPool call, and the encryptwallet RPC made later in
        # the test often takes even longer.
        self.add_nodes(self.num_nodes, self.extra_args, timewait=60)
        self.start_nodes()

    def run_test (self):
        tmpdir = self.options.tmpdir

        # generate 20 addresses to compare against the dump
        test_addr_count = 20
        addrs = {}
        for i in range(0,test_addr_count):
            addr = self.nodes[0].getnewaddress()
            vaddr = self.nodes[0].validateaddress(addr)  # V2 exposes HD path here
            assert_equal(vaddr["ismine"], True)
            addrs[addr] = vaddr["hdkeypath"]
        # Should be a no-op:
        self.nodes[0].keypoolrefill()

        # dump unencrypted wallet
        dumpUnencrypted = os.path.join(tmpdir, "node0", "wallet.unencrypted.dump")
        result = self.nodes[0].dumpwallet(dumpUnencrypted)
        assert_equal(result['filename'], os.path.abspath(dumpUnencrypted))

        records_before, master_before = read_dump(dumpUnencrypted)
        for addr, path in addrs.items():
            assert_equal(records_before[addr], ("label=", path))
        reserve_before = {addr for addr, record in records_before.items() if record[0] == "reserve=1"}
        assert_equal(len(reserve_before), 90 * 2)  # external and internal pools
        assert_equal(len(records_before), test_addr_count + 90 * 2)

        #encrypt wallet, restart, unlock and dump
        self.nodes[0].node_encrypt_wallet('test')
        self.start_node(0)
        self.nodes[0].walletpassphrase('test', 10)
        # Should be a no-op:
        self.nodes[0].keypoolrefill()
        dumpEncrypted = os.path.join(tmpdir, "node0", "wallet.encrypted.dump")
        self.nodes[0].dumpwallet(dumpEncrypted)

        records_after, master_after = read_dump(dumpEncrypted)
        # V2 encrypts the existing HD chain and replaces its reserve pools.
        assert_equal(master_after, master_before)
        for addr, path in addrs.items():
            assert_equal(records_after[addr], ("label=", path))
        for addr in reserve_before:
            assert_equal(records_after[addr], ("change=1", records_before[addr][1]))
        reserve_after = {addr for addr, record in records_after.items() if record[0] == "reserve=1"}
        assert_equal(len(reserve_after), 90 * 2)
        assert_equal(len(reserve_before & reserve_after), 0)
        assert_equal(len(records_after), test_addr_count + 90 * 4)

        # Overwriting should fail
        assert_raises_rpc_error(-8, "already exists", self.nodes[0].dumpwallet, dumpUnencrypted)

if __name__ == '__main__':
    WalletDumpTest().main ()
