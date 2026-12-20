/**
 * @file netsetting.hpp
 * @author Gianni Peschiutta (F4IKZ)
 * @brief Network settings and their validation
 * @version 0.1
 * @date 2026-12-19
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

#ifndef NETSETTING_HPP
#define NETSETTING_HPP

#include <Arduino.h>

constexpr char DEFAULT_HOSTNAME[] = "ham-esp32-rpt";

/**
 * @brief Network settings. An empty SSID means not configured, an empty password an open network
 */
struct NetSetting
{
    String ssid;
    String password;
    String hostname = DEFAULT_HOSTNAME;
};

/// 1 to 32 bytes, any character but the control ones
inline bool IsValidSsid (const String& pSsid)
{
    if (pSsid.length() < 1 || pSsid.length() > 32) return false;
    for (size_t i = 0; i < pSsid.length(); i++)
    {
        if ((unsigned char)pSsid[i] < ' ') return false;
    }
    return true;
}

/// Empty, or 8 to 63 printable ASCII characters
inline bool IsValidWifiPassword (const String& pPassword)
{
    if (pPassword.length() == 0) return true;
    if (pPassword.length() < 8 || pPassword.length() > 63) return false;
    for (size_t i = 0; i < pPassword.length(); i++)
    {
        if (pPassword[i] < ' ' || pPassword[i] > '~') return false;
    }
    return true;
}

/// 1 to 31 letters, digits and hyphens, no hyphen at both ends
inline bool IsValidHostname (const String& pHostname)
{
    size_t length = pHostname.length();
    if (length < 1 || length > 31) return false;
    if (pHostname[0] == '-' || pHostname[length - 1] == '-') return false;
    for (size_t i = 0; i < length; i++)
    {
        char c = pHostname[i];
        bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-';
        if (!ok) return false;
    }
    return true;
}

/**
 * @brief Check the settings entered by the user
 * @details An empty password keeps the current one for the same network, else the network is open
 * @return false if refused
 */
inline bool PrepareNetSetting (const NetSetting& pCurrent, NetSetting& pWanted)
{
    if (pWanted.password.length() == 0 && pWanted.ssid == pCurrent.ssid) pWanted.password = pCurrent.password;
    return IsValidSsid(pWanted.ssid) && IsValidWifiPassword(pWanted.password) && IsValidHostname(pWanted.hostname);
}

/**
 * @brief Delay before a new connection try, after pFailures failed tries in a row
 * @details 1 s, then twice longer each time, up to 30 s: a restarting access point is
 *          found again quickly, a missing one is not looked for continuously
 */
inline uint32_t ReconnectDelayMs (uint32_t pFailures)
{
    constexpr uint32_t FIRST_MS = 1000;
    constexpr uint32_t MAX_MS = 30000;
    return pFailures >= 5 ? MAX_MS : FIRST_MS << pFailures; // 1, 2, 4, 8, 16, then 30 s
}

#endif //NETSETTING_HPP
