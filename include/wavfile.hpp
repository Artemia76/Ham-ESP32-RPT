/**
 * @file wavfile.hpp
 * @author Gianni Peschiutta (F4IKZ)
 * @brief HAM-ESP32-RPT
 * @version 0.1
 * @date 2026-12-20
 * 
 * @copyright Copyright (c) 2026 Gianni Peschiutta (F4IKZ)
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * 
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *    This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 * 
 *    You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>
 */

#ifndef WAVFILE_HPP
#define WAVFILE_HPP

#include <cstddef>
#include <cstdint>
#include <cstring>

// Only format accepted for the announces, the one of the audio path. The web page converts the others
constexpr uint32_t WAV_RATE = 22050;
constexpr uint32_t WAV_BYTES_PER_S = WAV_RATE * 2; // Mono, 16 bits
constexpr uint32_t WAV_MAX_S = 10;
constexpr size_t WAV_HEADER = 44;
constexpr size_t WAV_MAX_SIZE = WAV_HEADER + WAV_BYTES_PER_S * WAV_MAX_S;
constexpr size_t ANNOUNCE_NAME_MAX = 32;

/**
 * @brief Check the name of an announce, without its extension
 * @details Letters, digits, space, '-' and '_'. Starts with a letter or a digit, no space at the end
 */
inline bool IsValidAnnounceName (const char* pName)
{
    auto alnum = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'); };
    size_t length = strlen(pName);
    if (length < 1 || length > ANNOUNCE_NAME_MAX) return false;
    if (!alnum(pName[0]) || pName[length - 1] == ' ') return false;
    for (size_t i = 0; i < length; i++)
    {
        char c = pName[i];
        if (!alnum(c) && c != ' ' && c != '-' && c != '_') return false;
    }
    return true;
}

/**
 * @brief Check a whole wav file: PCM, 22050 Hz, mono, 16 bits, 10 s at most, 44 bytes header
 */
inline bool IsValidWav (const uint8_t* pData, size_t pSize)
{
    auto word = [pData](size_t pos) { return (uint32_t)(pData[pos] | pData[pos + 1] << 8); };
    auto dword = [word](size_t pos) { return word(pos) | word(pos + 2) << 16; };

    if (pSize <= WAV_HEADER || pSize > WAV_MAX_SIZE || pSize % 2 != 0) return false;
    return memcmp(pData, "RIFF", 4) == 0 && dword(4) == pSize - 8 &&
        memcmp(pData + 8, "WAVEfmt ", 8) == 0 && dword(16) == 16 &&
        word(20) == 1 && word(22) == 1 && dword(24) == WAV_RATE &&
        dword(28) == WAV_BYTES_PER_S && word(32) == 2 && word(34) == 16 &&
        memcmp(pData + 36, "data", 4) == 0 && dword(40) == pSize - WAV_HEADER;
}

#endif //WAVFILE_HPP
