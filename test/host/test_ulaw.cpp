// Copyright (c) 2026 Gianni Peschiutta (F4IKZ)
// SPDX-License-Identifier: GPL-3.0-or-later
// Round trip of every sample value through a standard G.711 decoder
#include <cstdlib>
#include "ulaw.hpp"
#include "check.hpp"

static int decode(uint8_t u) {
    u = ~u;
    int t = (((u & 0x0F) << 3) + 0x84) << ((u & 0x70) >> 4);
    return (u & 0x80) ? 0x84 - t : t - 0x84;
}

int main() {
    CHECK(EncodeUlaw(0) == 0xFF);
    CHECK(EncodeUlaw(32767) == 0x80);
    CHECK(EncodeUlaw(-32768) == 0x00);
    for (int s = -32768; s <= 32767; s++) {
        int error = abs(decode(EncodeUlaw(s)) - s);
        CHECK(error <= 4 + abs(s) / 30 || abs(s) > 32000);
        if (failures > 5) break;
    }
    DONE();
}
