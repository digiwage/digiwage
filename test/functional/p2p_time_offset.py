#!/usr/bin/env python3
# Copyright (c) 2019 The DIGIWAGE developers
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.

import time

from test_framework.test_framework import DigiwageTestFramework
from test_framework.util import (
    assert_equal,
    connect_nodes_bi,
    set_node_times,
    wait_until
)

class TimeOffsetTest(DigiwageTestFramework):
    def set_test_params(self):
        self.setup_clean_chain = True
        self.num_nodes = 8
        self.enable_mocktime()

    def setup_network(self):
        # don't connect nodes yet
        self.setup_nodes()

    def check_connected_nodes(self):
        ni = [node.getnetworkinfo() for node in self.connected_nodes]
        assert_equal([x['connections'] for x in ni], [2] * len(ni))
        assert_equal([x['timeoffset'] for x in ni], [0] * len(ni))

    def run_test(self):
        # Nodes synced but not connected
        self.mocktime = int(time.time())
        set_node_times(self.nodes, self.mocktime)
        ni = [node.getnetworkinfo() for node in self.nodes]
        assert_equal([x['connections'] for x in ni], [0] * self.num_nodes)
        self.log.info("Nodes disconnected from each other. Time: %d" % self.mocktime)
        assert_equal([x['timeoffset'] for x in ni], [0] * self.num_nodes)
        self.log.info("Nodes have nTimeOffset 0")

        # Regtest uses a 5-second slot. Peers at an absolute offset of
        # 10 seconds or more are rejected; the median is capped at 5.
        offsets = {1: 4, 2: 6, 3: 8, 4: 9, 5: 10, 6: -2, 7: -4}
        for i, offset in offsets.items():
            self.nodes[i].setmocktime(self.mocktime + offset)

        self.connected_nodes = []

        def connect_and_check(i, expected_count, expected_offset):
            self.log.info("Connecting to node %d (offset %+d)", i, offsets[i])
            connect_nodes_bi(self.nodes, 0, i)
            self.connected_nodes.append(self.nodes[i])
            wait_until(lambda: self.nodes[0].getnetworkinfo()['connections'] == expected_count
                       and all(node.getnetworkinfo()['connections'] == 2
                               for node in self.connected_nodes), timeout=15)
            ni = self.nodes[0].getnetworkinfo()
            assert_equal(ni['connections'], expected_count)
            assert_equal(ni['timeoffset'], expected_offset)
            self.check_connected_nodes()

        # Four samples plus the initial zero give a median of +4.
        # Establish both initial peers before checking the median.
        connect_nodes_bi(self.nodes, 0, 1)
        self.connected_nodes.append(self.nodes[1])
        connect_and_check(2, 4, 4)
        connect_and_check(3, 6, 5)  # median +6, capped at +5
        connect_and_check(6, 8, 4)
        connect_and_check(4, 10, 5)  # median +6, capped at +5

        # At the strict rejection boundary, wait for explicit evidence of
        # rejection (not just a temporarily unchanged connection count).
        from pathlib import Path
        log = Path(self.nodes[0].datadir) / 'regtest' / 'debug.log'
        start = log.stat().st_size
        connect_nodes_bi(self.nodes, 0, 5)
        def rejected():
            with log.open('rb') as f:
                f.seek(start)
                return b'timeOffset (10 seconds) too large. Disconnecting node' in f.read()
        wait_until(rejected, timeout=15)
        wait_until(lambda: self.nodes[0].getnetworkinfo()['connections'] == 10
                   and self.nodes[5].getnetworkinfo()['connections'] == 0, timeout=15)
        assert_equal(self.nodes[0].getnetworkinfo()['timeoffset'], 5)
        connect_and_check(7, 12, 4)



if __name__ == '__main__':
    TimeOffsetTest().main()