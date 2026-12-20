/**
 * @file ulaw.hpp
 * @author Gianni Peschiutta (F4IKZ)
 * @brief G.711 mu-law encoder
 * @version 0.1
 * @date 2026-12-12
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

#ifndef ULAW_HPP
#define ULAW_HPP

#include <cstdint>

/**
 * @brief Encode a 16 bits sample on 8 bits, G.711 mu-law
 */
inline uint8_t EncodeUlaw(int16_t pSample)
{
    constexpr int BIAS = 0x84;
    constexpr int CLIP = 32635;

    int sign = pSample < 0 ? 0x80 : 0;
    int value = pSample < 0 ? -(int)pSample : pSample;
    if (value > CLIP) value = CLIP;
    value += BIAS;

    // Position of the highest bit, from 7 to 14
    int exponent = 31 - __builtin_clz((unsigned)value) - 7;
    int mantissa = (value >> (exponent + 3)) & 0x0F;
    return ~(sign | (exponent << 4) | mantissa);
}

#endif //ULAW_HPP
