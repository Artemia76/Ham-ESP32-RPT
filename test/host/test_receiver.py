"""Relay tests without network: python3 test/host/test_receiver.py"""
import os
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../relay"))
from receiver import MAX_BUFFER, PREBUFFER, SILENCE, Mixer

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
print("test_receiver.py: ok")
