#!/bin/sh
# Copyright (c) 2026 Gianni Peschiutta (F4IKZ)
# SPDX-License-Identifier: GPL-3.0-or-later
# Run the hardware independent tests on a PC: test/host/run.sh <ArduinoJson folder>
# Needs g++ and the OpenSSL headers. PlatformIO puts ArduinoJson in .pio/libdeps/*/ArduinoJson
set -e
cd "$(dirname "$0")"
python3 ../../scripts/check_license.py
json=${1:-$(ls -d ../../.pio/libdeps/*/ArduinoJson | head -1)}
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
flags="-std=gnu++20 -Wall -Wno-deprecated-declarations -Wno-delete-non-virtual-dtor -fsanitize=address,undefined -DARDUINOJSON_ENABLE_ARDUINO_STRING=1 -I. -Istub -I../../include -I$json/src"
g++ $flags test_setting.cpp -o "$out/setting" && "$out/setting"
g++ $flags test_users.cpp ../../src/usermanager.cpp stub/stub.cpp -lcrypto -o "$out/users" && "$out/users"
g++ $flags test_net.cpp ../../src/netconfig.cpp stub/stub.cpp -o "$out/net" && "$out/net"
g++ $flags test_ulaw.cpp -o "$out/ulaw" && "$out/ulaw"
g++ $flags test_tone.cpp -o "$out/tone" && "$out/tone"
g++ $flags test_wav.cpp -o "$out/wav" && "$out/wav"
python3 test_receiver.py
if command -v node > /dev/null; then
    node test_ota.js
    node test_announces.js "$out/10s.wav"
    "$out/wav" "$out/10s.wav"
fi
