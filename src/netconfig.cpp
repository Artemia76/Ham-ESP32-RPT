/**
 * @file netconfig.cpp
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

#include <ArduinoJson.h>
#include <Preferences.h>

#include "netconfig.hpp"
#include "netdriver.hpp"
#include "repeater.hpp"

/*****************************************************************************/

CNetConfig::CNetConfig () :
    _portal(false),
    _trial(false),
    _since(millis()),
    _action(NONE),
    _restart(false)
{
    _log = CLog::Create();

    String active, trial;
    Preferences storage;
    if (storage.begin("network", true))
    {
        active = storage.getString("active", "");
        // Often missing: do not let the library log an error
        if (storage.isKey("trial")) trial = storage.getString("trial", "");
        if (storage.isKey("failed")) _failed = storage.getString("failed", "");
        storage.end();
    }

    // First start of this firmware. "active" always exists afterwards, even empty
    bool first = active.isEmpty() && trial.isEmpty();
    NetDriver::Begin(first ? &_current : nullptr);
    if (first)
    {
        if (IsValidSsid(_current.ssid) && IsValidWifiPassword(_current.password))
        {
            _log->Message("Network settings taken from the previous firmware");
            _wanted = _current;
            _action = ADOPT;
        }
        else _current = NetSetting();
    }
    else if (Parse(trial, _current))
    {
        _log->Message("New network settings on trial");
        _trial = true;
    }
    else Parse(active, _current);

    _portal = _current.ssid.isEmpty();
}

/*****************************************************************************/

CNetConfig::~CNetConfig ()
{
}

/*****************************************************************************/

String CNetConfig::Serialize (const NetSetting& pSetting)
{
    JsonDocument json;
    json["ssid"] = pSetting.ssid;
    json["password"] = pSetting.password;
    json["hostname"] = pSetting.hostname;
    String output;
    serializeJson(json, output);
    return output;
}

/*****************************************************************************/

bool CNetConfig::Parse (const String& pJson, NetSetting& pSetting)
{
    JsonDocument json;
    if (deserializeJson(json, pJson)) return false;
    NetSetting result;
    result.ssid = json["ssid"] | "";
    result.password = json["password"] | "";
    result.hostname = json["hostname"] | "";
    if (!IsValidSsid(result.ssid) || !IsValidWifiPassword(result.password) || !IsValidHostname(result.hostname)) return false;
    pSetting = result;
    return true;
}

/*****************************************************************************/

void CNetConfig::OpenPortal ()
{
    _portal = true;
    Touch();
}

/*****************************************************************************/

bool CNetConfig::Try (NetSetting pSetting)
{
    if (!PrepareNetSetting(_current, pSetting)) return false;
    std::lock_guard<std::mutex> lock(_mutex);
    _wanted = pSetting;
    _action = TRY;
    return true;
}

/*****************************************************************************/

bool CNetConfig::Save (NetSetting pSetting)
{
    if (!PrepareNetSetting(_current, pSetting)) return false;
    std::lock_guard<std::mutex> lock(_mutex);
    _wanted = pSetting;
    _action = SAVE;
    return true;
}

/*****************************************************************************/

void CNetConfig::Reset ()
{
    std::lock_guard<std::mutex> lock(_mutex);
    _action = RESET;
}

/*****************************************************************************/

void CNetConfig::Confirm ()
{
    if (!_trial.exchange(false)) return;
    std::lock_guard<std::mutex> lock(_mutex);
    if (_action != NONE) return; // The user already wants something else
    _wanted = _current;
    _action = ADOPT;
}

/*****************************************************************************/

void CNetConfig::OnUpdate ()
{
    // Flash writes freeze both cores: never while transmitting
    if (!CRepeater::Create()->IsIdle()) return;

    if (_restart)
    {
        // The loop itself empties this queue: never wait for a free place
        if (CRepeater::Create()->RequestRestart(0)) _restart = false;
        return;
    }

    std::lock_guard<std::mutex> lock(_mutex);
    uint32_t elapsed = millis() - _since;
    if (_action == NONE)
    {
        if (_portal)
        {
            // Opened by the button: back to the known settings
            if (!_current.ssid.isEmpty() && elapsed >= NET_PORTAL_MS) _action = CLOSE_PORTAL;
        }
        else if (_trial && elapsed >= NET_TRIAL_MS) _action = DROP;
    }
    if (_action == NONE) return;

    bool ok = Write(_action);
    if (!ok) _log->Message("Failed to save the network settings", CLog::ERROR);
    _restart = _action == DROP || (ok && _action != ADOPT);
    _trial = false;
    _action = NONE;
}

/*****************************************************************************/

bool CNetConfig::Write (Action pAction)
{
    if (pAction == CLOSE_PORTAL)
    {
        _log->Message("Setup portal not used, closing");
        return true;
    }

    Preferences storage;
    if (!storage.begin("network", false)) return false;
    bool ok = true;
    auto put = [&](const char* key, const String& value) { ok = storage.putString(key, value) == value.length() && ok; };
    auto remove = [&](const char* key) { if (storage.isKey(key)) storage.remove(key); };

    switch (pAction)
    {
        case ADOPT:
        case SAVE:
            put("active", Serialize(_wanted));
            if (ok) remove("trial"); // Last, if the power is lost between both
            remove("failed");
            _log->Message("Network settings saved");
            break;
        case TRY:
            put("trial", Serialize(_wanted));
            remove("failed");
            break;
        case DROP:
            _log->Message("No connection with the new network settings, back to the previous ones", CLog::ERROR);
            // Must exist: the copy of the previous firmware is only read once
            if (!storage.isKey("active")) put("active", "{}");
            put("failed", _current.ssid);
            remove("trial");
            break;
        case RESET:
            NetDriver::Erase();
            put("active", "{}");
            remove("trial");
            remove("failed");
            _log->Message("Network settings erased");
            break;
        default:
            break;
    }
    storage.end();
    return ok;
}
