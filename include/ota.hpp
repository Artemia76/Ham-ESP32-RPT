/**
 * @file ota.hpp
 * @author Gianni Peschiutta (F4IKZ)
 * @brief Firmware and web files update from the web interface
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

#ifndef OTA_HPP
#define OTA_HPP

#include <atomic>
#include <ESPAsyncWebServer.h>

#include "appevent.hpp"
#include "log.hpp"
#include "singleton.hpp"
#include "timer.hpp"

/**
 * @brief Update the firmware or the web files
 * @details Flash writes freeze both cores: the repeater is put in maintenance first
 *          and the update is refused while transmitting. A new firmware is confirmed
 *          only once audio and web server are running, otherwise the bootloader goes
 *          back to the previous one.
 */
class COta : public CSingleTon<COta>, CAppEvent
{
    friend class CSingleTon<COta>;
public:

    /**
     * @brief Declare the routes, recovery page included
     */
    void Register (AsyncWebServer& pServer);

protected:

    /**
     * @brief Confirm or cancel a new firmware
     */
    void OnUpdate ();

private:
    COta ();
    ~COta ();

    void AddRoute (AsyncWebServer& pServer, const char* pUri, bool pFirmware);
    void Begin (AsyncWebServerRequest* pRequest, const uint8_t* pData, size_t pLen, size_t pTotal, bool pFirmware);
    void Fail (int pCode, const String& pError);
    void Release ();
    void Answer (AsyncWebServerRequest* pRequest);
    void CheckNewFirmware ();

    CLog* _log;
    CTimer _t1s;
    std::atomic<bool> _pending; // Firmware waiting for its confirmation

    // Used by the network task only
    AsyncWebServerRequest* _owner; // Request being processed
    bool _running;   // Update started and not finished
    bool _maintenance;  // Repeater stopped by the update
    bool _filesErased;  // Web files being replaced, restart needed
    bool _kept;         // Announces of the user in memory
    int _code;       // HTTP answer
    String _error;
};

#endif //OTA_HPP
