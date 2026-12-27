#!/usr/bin/env python3
# Copyright (c) 2026 Gianni Peschiutta (F4IKZ)
# SPDX-License-Identifier: GPL-3.0-or-later
"""Receive the repeater audio and send it to Icecast through ffmpeg.

Protocol (TCP): the repeater sends "HAMRPT2 <token>\\n" ("HAMRPT1" for the first firmwares),
gets "OK\\n", then sends frames made of a type (1 byte), a length (2 bytes, big endian) and data.
Type 'A': mu-law, 22050 Hz, mono. Type 'K': keep alive, empty.
Type 'S' (version 2): state of the repeater, S-meter (1 byte), then bit 0: RX, bit 1: TX.

The state is written to STATUS_FILE each second, for the public page.

The repeater only sends its transmissions: silence is added here, to keep the public
stream running continuously.
"""
import asyncio
import hmac
import json
import logging
import os
import signal
import sys
import time

RATE = 22050                # One byte per sample
SILENCE = b"\xff"
PREBUFFER = RATE * 3 // 10  # Audio kept before playing, hides network jitter
MAX_BUFFER = RATE * 3       # Oldest audio is dropped above, limits the delay
TICK = 0.04
FRAME_TIMEOUT = 15          # The repeater sends a keep alive every 5 s
LOGIN_TIMEOUT = 5
VERSIONS = (b"HAMRPT1", b"HAMRPT2")
STATUS_PERIOD = 1
STATUS_TIMEOUT = 10         # The repeater sends its state at least every 2 s

log = logging.getLogger("receiver")


class Mixer:
    """Turn bursts of audio into a continuous stream."""

    def __init__(self):
        self.buffer = bytearray()
        self.playing = False
        self.last_data = 0.0

    def push(self, data, now):
        self.buffer += data
        self.last_data = now
        if len(self.buffer) > MAX_BUFFER:
            del self.buffer[:len(self.buffer) - MAX_BUFFER]

    def pull(self, count, now):
        if not self.playing:
            # A short transmission may never fill the prebuffer
            waited = now - self.last_data > 0.3
            self.playing = len(self.buffer) >= PREBUFFER or (waited and len(self.buffer) > 0)
            if not self.playing:
                return SILENCE * count
        data = bytes(self.buffer[:count])
        del self.buffer[:count]
        if len(data) < count:
            self.playing = False
            data += SILENCE * (count - len(data))
        return data


class Status:
    """Last state received from the repeater, for the public page."""

    def __init__(self, name=""):
        self.name = name  # Shown on the public page, empty for its default title
        self.s = 0
        self.rx = False
        self.tx = False
        self.received = None  # Time of the last state, None while disconnected

    def update(self, data, now):
        if len(data) != 2:
            raise ValueError("bad state frame")
        self.s = min(data[0], 13)
        self.rx = bool(data[1] & 1)
        self.tx = bool(data[1] & 2)
        self.received = now

    def disconnected(self):
        self.received = None

    def to_json(self, now, wall_time):
        online = self.received is not None and now - self.received < STATUS_TIMEOUT
        state = {"online": online, "time": int(wall_time)}
        if self.name:
            state["name"] = self.name
        if online:
            state.update(s=self.s, rx=self.rx, tx=self.tx)
        return json.dumps(state)


def write_status(path, text):
    """Replace the file at once: the web server never reads a partial one."""
    temporary = path + ".tmp"
    with open(temporary, "w") as output:
        output.write(text)
    os.replace(temporary, path)


async def publish(status, path):
    while True:
        try:
            write_status(path, status.to_json(time.monotonic(), time.time()))
        except OSError as error:
            log.warning("unable to write %s: %s", path, error)
            await asyncio.sleep(30)
        await asyncio.sleep(STATUS_PERIOD)


class Receiver:
    def __init__(self, token, mixer, status=None):
        self.token = token.encode()
        self.mixer = mixer
        self.status = status or Status()
        self.current = None  # Only one repeater at a time

    async def handle(self, reader, writer):
        peer = writer.get_extra_info("peername")
        try:
            line = await asyncio.wait_for(reader.readline(), LOGIN_TIMEOUT)
            version, _, token = line.rstrip(b"\r\n").partition(b" ")
            # Always compare the token, so that the time does not tell what was wrong
            if not hmac.compare_digest(token, self.token) or version not in VERSIONS:
                log.warning("%s refused", peer)
                await asyncio.sleep(1)
                writer.write(b"NO\n")
                await writer.drain()
                return
            if self.current:
                self.current.close()  # Probably a lost connection
            self.current = writer
            writer.write(b"OK\n")
            await writer.drain()
            log.info("%s connected", peer)
            while True:
                header = await asyncio.wait_for(reader.readexactly(3), FRAME_TIMEOUT)
                data = await asyncio.wait_for(
                    reader.readexactly(int.from_bytes(header[1:], "big")), FRAME_TIMEOUT)
                if header[:1] == b"A":
                    self.mixer.push(data, time.monotonic())
                elif header[:1] == b"S":
                    self.status.update(data, time.monotonic())
                elif header[:1] != b"K":
                    log.warning("%s sent an unknown frame", peer)
                    return
        except (asyncio.IncompleteReadError, asyncio.TimeoutError, ValueError, OSError) as error:
            log.info("%s lost: %s", peer, type(error).__name__)
        finally:
            if self.current is writer:
                self.current = None
                self.status.disconnected()
            writer.close()


def ffmpeg_command(output, name):
    return ["ffmpeg", "-hide_banner", "-loglevel", "warning", "-nostdin",
            "-f", "mulaw", "-ar", str(RATE), "-ac", "1", "-i", "pipe:0",
            # Remove the CTCSS tone, keep the voice band
            "-af", "highpass=f=250,highpass=f=250,lowpass=f=4000",
            "-c:a", "libmp3lame", "-b:a", "48k", "-flush_packets", "1",
            "-ice_name", name, "-ice_public", "0",
            "-content_type", "audio/mpeg", "-f", "mp3", output]


async def play(mixer, output, name):
    """Feed ffmpeg in real time, restart it if it stops (Icecast restarted...)."""
    while True:
        process = await asyncio.create_subprocess_exec(
            *ffmpeg_command(output, name), stdin=asyncio.subprocess.PIPE)
        start, sent = time.monotonic(), 0
        try:
            while process.returncode is None:
                await asyncio.sleep(TICK)
                now = time.monotonic()
                count = int((now - start) * RATE) - sent
                if count > RATE * 5:  # Machine suspended: do not try to catch up
                    start, sent = now, 0
                    continue
                process.stdin.write(mixer.pull(count, now))
                await asyncio.wait_for(process.stdin.drain(), 10)
                sent += count
        except (OSError, asyncio.TimeoutError):
            pass
        finally:
            if process.returncode is None:
                process.kill()
            await process.wait()
        log.warning("ffmpeg stopped, new try in 3 s")
        await asyncio.sleep(3)


async def main():
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(message)s")
    token = os.environ.get("RELAY_TOKEN", "")
    if not 16 <= len(token) <= 64:
        sys.exit("RELAY_TOKEN must have 16 to 64 characters")
    mixer = Mixer()
    name = os.environ.get("STREAM_NAME", "")
    status = Status(name)
    receiver = Receiver(token, mixer, status)
    server = await asyncio.start_server(receiver.handle, "0.0.0.0", int(os.environ.get("RELAY_PORT", "8010")), limit=4096)
    task = asyncio.current_task()
    for stop in (signal.SIGTERM, signal.SIGINT):
        asyncio.get_running_loop().add_signal_handler(stop, task.cancel)
    async with server:
        try:
            await asyncio.gather(
                play(mixer, os.environ["OUTPUT_URL"], name or "Ham repeater"),
                publish(status, os.environ.get("STATUS_FILE", "/opt/relay/web/live/status.json")))
        except asyncio.CancelledError:
            pass


if __name__ == "__main__":
    asyncio.run(main())
