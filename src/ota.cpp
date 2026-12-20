/**
 * @file ota.cpp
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

#include <ArduinoJson.h>
#include <esp_ota_ops.h>
#include <LittleFS.h>
#include <Update.h>

#include "ota.hpp"
#include "announces.hpp"
#include "audio.hpp"
#include "repeater.hpp"
#include "webserver.hpp"

// Embedded files, see board_build.embed_txtfiles
extern const char OTA_JS[] asm("_binary_embed_ota_js_start");
extern const char RECOVERY_HTML[] asm("_binary_embed_recovery_html_start");

constexpr uint32_t CONFIRM_AFTER_MS = 30000;      // Stay up at least this time
constexpr uint32_t ROLLBACK_AFTER_MS = 5 * 60000; // Not working after this time

/**
 * @brief Called by the Arduino core at boot: the new firmware is checked later by COta
 */
extern "C" bool verifyRollbackLater ()
{
    return true;
}

/*****************************************************************************/

COta::COta () :
    _t1s(1000, std::bind(&COta::CheckNewFirmware, this)),
    _pending(false),
    _owner(nullptr),
    _running(false),
    _maintenance(false),
    _filesErased(false),
    _kept(false),
    _code(0)
{
    _log = CLog::Create();
    esp_ota_img_states_t state;
    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK)
    {
        _pending = (state == ESP_OTA_IMG_PENDING_VERIFY);
    }
    if (_pending) _log->Message("New firmware, waiting for confirmation");
}

/*****************************************************************************/

COta::~COta ()
{
}

/*****************************************************************************/

void COta::OnUpdate ()
{
    if (_pending) _t1s.Update();
}

/*****************************************************************************/

void COta::CheckNewFirmware ()
{
    // Both outcomes write in flash: not while transmitting
    if (!CRepeater::Create()->IsIdle() || millis() < CONFIRM_AFTER_MS) return;

    if (CAudio::Create()->IsReady() && CWebServer::Create()->IsOnline())
    {
        esp_ota_mark_app_valid_cancel_rollback();
        _pending = false;
        _log->Message("New firmware confirmed");
    }
    else if (millis() >= ROLLBACK_AFTER_MS)
    {
        _log->Message("New firmware not working, back to the previous one", CLog::ERROR);
        esp_ota_mark_app_invalid_rollback_and_reboot();
        _pending = false; // Only reached if there is no previous firmware
    }
}

/*****************************************************************************/

void COta::Register (AsyncWebServer& pServer)
{
    AddRoute(pServer, "/admin/ota/firmware", true);
    AddRoute(pServer, "/admin/ota/files", false);

    pServer.on("/ota.js", HTTP_GET, [](AsyncWebServerRequest* request)
    {
        request->send(200, "text/javascript", (const uint8_t*)OTA_JS, strlen(OTA_JS));
    });

    pServer.on("/recovery", HTTP_GET, [](AsyncWebServerRequest* request)
    {
        request->send(200, "text/html", (const uint8_t*)RECOVERY_HTML, strlen(RECOVERY_HTML));
    });
}

/*****************************************************************************/

void COta::AddRoute (AsyncWebServer& pServer, const char* pUri, bool pFirmware)
{
    pServer.on(pUri, HTTP_POST,
        [this](AsyncWebServerRequest* request) { Answer(request); },
        nullptr,
        [this, pFirmware](AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total)
        {
            if (index == 0) Begin(request, data, len, total, pFirmware);
            if (request != _owner || !_running) return; // Refused, the rest is ignored

            if (Update.write(data, len) != len)
            {
                Fail(500, Update.errorString());
            }
            else if (index + len == total)
            {
                if (Update.end())
                {
                    _running = false;
                    _code = 200;
                }
                else
                {
                    Fail(400, Update.errorString());
                }
            }
        });
}

/*****************************************************************************/

void COta::Begin (AsyncWebServerRequest* pRequest, const uint8_t* pData, size_t pLen, size_t pTotal, bool pFirmware)
{
    // Refused requests are answered by Answer(), once the body is received
    const char* error;
    if (CWebServer::CheckAccess(pRequest, UserRole::ADMINISTRATOR, error) != 200) return;
    if (_owner != nullptr) return;

    _owner = pRequest;
    _running = false;
    _maintenance = false;
    _filesErased = false;
    _kept = false;
    _code = 400;
    _error = "Invalid file";
    pRequest->onDisconnect([this, pRequest]()
    {
        if (_owner != pRequest) return;
        if (_running) Fail(500, "Connection lost");
        Release();
    });

    const String& hash = pRequest->header("X-SHA256");
    if (hash.length() != 64) return;
    // The first part may be very short, the page already made the same check
    if (!pFirmware && pLen >= 16 && memcmp(pData + 8, "littlefs", 8) != 0) return;

    // The other partition still holds the firmware to go back to
    if (_pending)
    {
        _code = 409;
        _error = "Previous update not confirmed yet";
        return;
    }

    if (!CRepeater::Create()->EnterMaintenance())
    {
        _code = 409;
        _error = "Repeater is transmitting";
        return;
    }

    _maintenance = true;
    _log->Message(pFirmware ? "Firmware update" : "Web files update");
    if (!pFirmware)
    {
        // The announces of the user are in the same partition
        bool busy = CAnnounces::Create()->IsBusy();
        if (busy || !CAnnounces::Create()->Save())
        {
            _code = busy ? 409 : 500;
            _error = busy ? "Announces are being changed" : "Unable to keep the announces";
            return;
        }
        _kept = true;
    }
    _running = true;
    if (!Update.begin(pTotal, pFirmware ? U_FLASH : U_FLASHFS) || !Update.setSHA256(hash.c_str()))
    {
        Fail(400, Update.errorString());
        return;
    }
    if (!pFirmware)
    {
        // Announces are read from there. Always ends with a restart.
        CAudio::Create()->Suspend();
        LittleFS.end();
        _filesErased = true;
    }
}

/*****************************************************************************/

void COta::Fail (int pCode, const String& pError)
{
    Update.abort();
    _running = false;
    _code = pCode;
    _error = pError;
    _log->Message("Update failed: " + pError, CLog::ERROR);
}

/*****************************************************************************/

void COta::Release ()
{
    if (_filesErased)
    {
        CAnnounces::Create()->Restore(_code == 200); // Then restarts
    }
    else if (_code == 200)
    {
        CRepeater::Create()->RequestRestart();
    }
    else if (_maintenance)
    {
        if (_kept) CAnnounces::Create()->Discard();
        CRepeater::Create()->LeaveMaintenance();
    }
    _owner = nullptr;
}

/*****************************************************************************/

void COta::Answer (AsyncWebServerRequest* pRequest)
{
    const char* error = nullptr;
    int code = CWebServer::CheckAccess(pRequest, UserRole::ADMINISTRATOR, error);
    if (code != 200)
    {
        CWebServer::SendStatus(pRequest, code, error);
    }
    else if (pRequest != _owner)
    {
        // Empty body, or another update is running
        CWebServer::SendStatus(pRequest, _owner != nullptr ? 409 : 400, "Update refused");
    }
    else
    {
        // Release() is called once the connection is closed
        CWebServer::SendStatus(pRequest, _code, _error.c_str());
    }
}
