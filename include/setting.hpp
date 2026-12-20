/**
 * @file setting.hpp
 * @author Gianni Peschiutta (F4IKZ)
 * @brief Parse and check commands received from the web interface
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

#ifndef SETTING_HPP
#define SETTING_HPP

#include <cerrno>
#include <cstdlib>
#include <cstring>

/**
 * @brief Command from the web interface, small enough to be queued by value
 */
struct Setting
{
    enum Id { ENABLE, SQUELCH, MAG, TOT, START_VOL, RB_VOL, END_VOL, TEST, RESTART };
    Id id;
    int value;
};

constexpr int SQUELCH_MIN = 1;
constexpr int SQUELCH_MAX = 13;
constexpr int TOT_MIN = 30;
constexpr int TOT_MAX = 600;

inline int Clamp(int pValue, int pMin, int pMax)
{
    return pValue < pMin ? pMin : (pValue > pMax ? pMax : pValue);
}

/**
 * @brief Convert a key and its value to a command
 * @return false if the key is unknown or the value is not valid. Numbers out of
 *         range are brought back to the nearest limit.
 */
inline bool ParseSetting(const char* pKey, const char* pValue, Setting& pResult)
{
    struct Range { const char* key; Setting::Id id; int min; int max; };
    static const Range ranges[] = {
        {"Sql",      Setting::SQUELCH,   SQUELCH_MIN, SQUELCH_MAX},
        {"Mag",      Setting::MAG,       0,           100},
        {"TOT",      Setting::TOT,       TOT_MIN,     TOT_MAX},
        {"StartVol", Setting::START_VOL, 0,           100},
        {"RBVol",    Setting::RB_VOL,    0,           100},
        {"EndVol",   Setting::END_VOL,   0,           100}};

    if (strcmp(pKey, "Rep") == 0)
    {
        bool on = strcmp(pValue, "true") == 0;
        if (!on && strcmp(pValue, "false") != 0) return false;
        pResult = {Setting::ENABLE, on};
        return true;
    }
    if (strcmp(pKey, "Test") == 0)    { pResult = {Setting::TEST, 1};    return true; }
    if (strcmp(pKey, "Restart") == 0) { pResult = {Setting::RESTART, 1}; return true; }

    for (const Range& range : ranges)
    {
        if (strcmp(pKey, range.key) != 0) continue;
        char* end = nullptr;
        errno = 0;
        long value = strtol(pValue, &end, 10);
        if (end == pValue || *end != '\0' || errno == ERANGE) return false;
        if (value < range.min) value = range.min;
        if (value > range.max) value = range.max;
        pResult = {range.id, (int)value};
        return true;
    }
    return false;
}

#endif //SETTING_HPP
