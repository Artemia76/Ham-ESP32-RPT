/**
 * @file netconfig.hpp
 * @author Gianni Peschiutta (F4IKZ)
 * @brief Network settings storage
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

#ifndef NETCONFIG_HPP
#define NETCONFIG_HPP

#include <atomic>
#include <mutex>

#include "appevent.hpp"
#include "log.hpp"
#include "netsetting.hpp"
#include "singleton.hpp"

constexpr uint32_t NET_TRIAL_MS = 2 * 60000;   // New settings dropped without IP address after this time
constexpr uint32_t NET_PORTAL_MS = 10 * 60000; // Portal opened by the button closed after this time

/**
 * @brief Network settings, kept in NVS
 * @details New settings are first on trial: they replace the previous ones once an
 *          IP address is received, else the previous ones come back.
 *          Without any setting, the setup portal is opened.
 */
class CNetConfig : public CSingleTon<CNetConfig>, CAppEvent
{
    friend class CSingleTon<CNetConfig>;
public:

    /// Settings in use, they never change before the next restart
    const NetSetting& Current () const { return _current; }

    /// True if the setup portal replaces the normal operation
    bool IsPortal () const { return _portal; }

    /// Network of the last trial, empty if it succeeded
    const String& FailedSsid () const { return _failed; }

    /// Open the portal even if there are settings, to be called before the web server starts
    void OpenPortal ();

    /// Somebody uses the portal: do not close it now
    void Touch () { _since = millis(); }

    /**
     * @brief Restart with new settings, on trial
     * @return false if refused
     */
    bool Try (NetSetting pSetting);

    /**
     * @brief Restart with new settings, without trial
     * @return false if refused
     */
    bool Save (NetSetting pSetting);

    /// Forget everything and restart
    void Reset ();

    /// IP address received: the settings on trial are adopted
    void Confirm ();

protected:

    /// Write pending changes while the repeater is idle
    void OnUpdate ();

private:
    enum Action { NONE, ADOPT, SAVE, TRY, DROP, RESET, CLOSE_PORTAL };

    CNetConfig ();
    ~CNetConfig ();

    static String Serialize (const NetSetting& pSetting);
    static bool Parse (const String& pJson, NetSetting& pSetting);
    bool Write (Action pAction);

    CLog* _log;
    NetSetting _current;
    NetSetting _wanted;
    String _failed;
    bool _portal;
    std::atomic<bool> _trial;
    std::atomic<uint32_t> _since; // Start of the trial, or last use of the portal
    std::mutex _mutex; // Protects _wanted and _action
    Action _action;
    bool _restart;
};

#endif //NETCONFIG_HPP
