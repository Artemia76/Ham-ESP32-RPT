# Copyright (c) 2026 Gianni Peschiutta (F4IKZ)
# SPDX-License-Identifier: GPL-3.0-or-later
"""Relay tests without network: python3 test/host/test_receiver.py"""
import os
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../relay"))
import asyncio
import json
import tempfile
from receiver import MAX_BUFFER, PREBUFFER, SILENCE, Mixer, Receiver, Status, write_status

m = Mixer()
assert m.pull(100, 0) == SILENCE * 100
m.push(b"a" * (PREBUFFER - 1), 1.0)
assert m.pull(100, 1.1) == SILENCE * 100            # Still filling
m.push(b"b", 1.1)
assert m.pull(100, 1.1) == b"a" * 100               # Started
m.pull(PREBUFFER - 200, 1.2)
assert m.pull(200, 1.3) == b"a" * 99 + b"b" + SILENCE * 100  # End of transmission
m.push(b"c" * 10, 2.0)
assert m.pull(20, 2.1) == SILENCE * 20              # Short burst waits...
assert m.pull(20, 2.5) == b"c" * 10 + SILENCE * 10  # ...and is played anyway
m.push(b"d" * (MAX_BUFFER * 2), 3.0)
assert len(m.buffer) == MAX_BUFFER

# State of the repeater
st = Status()
assert json.loads(st.to_json(0, 1000.4)) == {"online": False, "time": 1000}
st.update(bytes([7, 1]), 5.0)
assert json.loads(st.to_json(6.0, 1001)) == {"online": True, "time": 1001, "s": 7, "rx": True, "tx": False}
st.update(bytes([200, 3]), 7.0)
assert json.loads(st.to_json(7.0, 1002))["s"] == 13 and json.loads(st.to_json(7.0, 1002))["tx"]
assert not json.loads(st.to_json(17.5, 1012))["online"]  # Nothing received for too long
named = Status("Relais F5ZEV")
assert json.loads(named.to_json(0, 1000)) == {"online": False, "time": 1000, "name": "Relais F5ZEV"}
named.update(bytes([3, 0]), 1.0)
assert json.loads(named.to_json(2.0, 1001))["name"] == "Relais F5ZEV"
for bad in (b"", b"\x01", b"\x01\x02\x03"):
    try:
        st.update(bad, 8.0)
        assert False
    except ValueError:
        pass
with tempfile.TemporaryDirectory() as folder:
    path = os.path.join(folder, "status.json")
    write_status(path, "{}")
    write_status(path, st.to_json(8.0, 1003))
    assert json.load(open(path))["s"] == 13 and os.listdir(folder) == ["status.json"]


# Full connection, through a local socket
async def session(hello, frames):
    receiver = Receiver("0123456789abcdef", Mixer())
    server = await asyncio.start_server(receiver.handle, "127.0.0.1", 0)
    port = server.sockets[0].getsockname()[1]
    reader, writer = await asyncio.open_connection("127.0.0.1", port)
    writer.write(hello)
    answer = await reader.read(3)
    states = []
    if answer == b"OK\n":
        for frame in frames:
            writer.write(frame)
            await writer.drain()
            await asyncio.sleep(0.05)
            states.append(json.loads(receiver.status.to_json(time.monotonic(), 0))["online"])
    writer.close()
    await asyncio.sleep(0.05)
    after = receiver.status.received
    server.close()
    return answer, states, after

import time
answer, states, after = asyncio.run(session(b"HAMRPT2 0123456789abcdef\n", [b"K\0\0", b"S\0\x02\x05\x03", b"A\0\x02\xff\xff"]))
assert answer == b"OK\n" and states == [False, True, True] and after is None  # Offline once disconnected
assert asyncio.run(session(b"HAMRPT1 0123456789abcdef\n", []))[0] == b"OK\n"  # First firmwares
for hello in (b"HAMRPT3 0123456789abcdef\n", b"HAMRPT2 0123456789abcdeX\n", b"HAMRPT2\n"):
    assert asyncio.run(session(hello, []))[0] == b"NO\n", hello
print("test_receiver.py: ok")
