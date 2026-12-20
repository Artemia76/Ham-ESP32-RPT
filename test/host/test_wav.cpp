// Copyright (c) 2026 Gianni Peschiutta (F4IKZ)
// SPDX-License-Identifier: GPL-3.0-or-later
// Names and files of the announces, with the files delivered with the firmware
#include <cstdint>
// Same macro as Arduino.h: it silently replaces any function of this name
inline uint16_t makeWord(uint16_t w) { return w; }
#define word(...) makeWord(__VA_ARGS__)
#include "wavfile.hpp"
#undef word
#include "check.hpp"
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using Bytes = std::vector<uint8_t>;

static Bytes Load(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    return Bytes(std::istreambuf_iterator<char>(file), {});
}

static void Put(Bytes& wav, size_t pos, uint32_t value) {
    for (int i = 0; i < 4; i++) wav[pos + i] = value >> (8 * i);
}

static bool Valid(const Bytes& wav) { return IsValidWav(wav.data(), wav.size()); }

int main(int argc, char** argv) {
    if (argc > 1) CHECK(Valid(Load(argv[1]))); // 10 s file made by the web page
    CHECK(IsValidAnnounceName("a") && IsValidAnnounceName("Bonjour F5ZEV_2-b"));
    CHECK(IsValidAnnounceName(std::string(32, 'a').c_str()) && !IsValidAnnounceName(std::string(33, 'a').c_str()));
    for (const char* name : {"", "-", " a", "a ", ".tmp", "a.wav", "../x", "a/b", "a\\b", "été", "a\nb", "a\"b", "_a"})
        CHECK(!IsValidAnnounceName(name));

    for (const char* name : {"welcome", "beep", "end"}) {
        Bytes wav = Load(std::string("../../data/wav/") + name + ".wav");
        CHECK(Valid(wav) && IsValidAnnounceName(name));
    }

    const Bytes good = Load("../../data/wav/beep.wav");
    for (size_t size = 0; size <= WAV_HEADER; size++) CHECK(!Valid(Bytes(good.begin(), good.begin() + size)));
    CHECK(!Valid(Bytes(good.begin(), good.end() - 2))); // Truncated
    Bytes longer = good;
    longer.resize(good.size() + 2);
    CHECK(!Valid(longer));
    for (size_t pos = 0; pos < WAV_HEADER; pos++) { // Any other header is refused
        Bytes wav = good;
        wav[pos] ^= 1;
        CHECK(!Valid(wav));
    }

    auto sized = [&](size_t size) {
        Bytes wav = good;
        wav.resize(size);
        Put(wav, 4, size - 8);
        Put(wav, 40, size - WAV_HEADER);
        return wav;
    };
    CHECK(WAV_MAX_SIZE == 441044);
    CHECK(Valid(sized(WAV_MAX_SIZE)) && !Valid(sized(WAV_MAX_SIZE + 2)));
    CHECK(Valid(sized(46)) && !Valid(sized(47)));
    DONE();
}
