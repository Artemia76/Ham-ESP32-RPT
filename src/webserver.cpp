/**
 * @file webserver.cpp
 * @author Gianni Peschiutta (F4IKZ)
 * @brief HAM-ESP32-RPT
 * @version 0.1
 * @date 2025-02-13
 * 
 * @copyright Copyright (c) 2025 Gianni Peschiutta (F4IKZ)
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

#include <algorithm>
#include <LittleFS.h>
#include <AsyncTCP.h>
#include <ArduinoJson.h>
#include <ESPmDNS.h>
#include <esp_heap_caps.h>
#include <esp_mac.h>
#include <esp_wifi.h>
#include <esp_timer.h>
#include <nvs.h>

#include "webserver.hpp"
#include "announces.hpp"
#include "netconfig.hpp"
#include "ota.hpp"
#include "usermanager.hpp"
#include "repeater.hpp"
#include "streamer.hpp"
#include "txguard.hpp"

#ifndef FW_VERSION
#define FW_VERSION "unknown"
#endif

// Embedded file, see board_build.embed_txtfiles
extern const char SETUP_HTML[] asm("_binary_embed_setup_html_start");

// Setup portal. The password is public: it only avoids sending the settings in clear over the air
constexpr char PORTAL_PASSWORD[] = "ham-esp32-rpt";

CWebServer::CWebServer () :
    _server (80),
    _initialized(false),
    _serverStarted(false),
    _t1s(1000,std::bind(&CWebServer::OnTimer1S, this)),
    _t30s(30000,std::bind(&CWebServer::OnTimer30S, this))
{
    _log = CLog::Create();
    _network = CNetConfig::Create();
    _log->Message ("Starting WebServer... ");
    // Needed even without its routes: it goes back to the previous firmware if this one is not reachable
    COta* ota = COta::Create();
    if (_network->IsPortal())
    {
        RegisterPortal();
        _initialized = true;
        return;
    }
    if(!LittleFS.begin())
    {
        // Go on: the web files can be sent again from the recovery page
        _log->Message ("LittleFS Mounting Error...", CLog::ERROR);
    }

    // Setup Wifi (the host name is only read when the station interface starts)
    WiFi.setHostname(_network->Current().hostname.c_str());

    // Handlers capture this: CWebServer::Create() must not be called from another
    // task before the constructor has returned
    WiFi.onEvent([this](WiFiEvent_t event, WiFiEventInfo_t info) { WiFiStationConnected(event, info); },
        WiFiEvent_t::ARDUINO_EVENT_WIFI_STA_CONNECTED);
    WiFi.onEvent([this](WiFiEvent_t event, WiFiEventInfo_t info) { WiFiGotIP(event, info); },
        WiFiEvent_t::ARDUINO_EVENT_WIFI_STA_GOT_IP);
    WiFi.onEvent([this](WiFiEvent_t event, WiFiEventInfo_t info) { WiFiStationDisconnected(event, info); },
        WiFiEvent_t::ARDUINO_EVENT_WIFI_STA_DISCONNECTED);

    //--------------------------------------------SERVER
    _server.on("/login.html", HTTP_GET, [](AsyncWebServerRequest *request)
    {
        SendPage(request, "/web/login.html");
    });

    _server.on("/", HTTP_GET, [](AsyncWebServerRequest *request)
    {
        SessionInfo session;
        if (!CUserManager::Create()->validateSession(GetToken(request), session))
        {
            request->redirect("/login.html");
            return;
        }
        SendPage(request, "/web/index.html");
    });

    ota->Register(_server);
    CAnnounces::Create()->Register(_server);

    // Slow down password guessing
    _loginLimit.setMaxRequests(10);
    _loginLimit.setWindowSize(60);

    _server.on("/auth/login", HTTP_POST, [](AsyncWebServerRequest *request)
    {
        String token;
        if (CUserManager::Create()->authenticate(Param(request, "username"), Param(request, "password"), token))
        {
            AsyncWebServerResponse *response = request->beginResponse(200, "application/json", "{\"status\":\"ok\"}");
            response->addHeader("Set-Cookie", "session=" + token + "; Path=/; HttpOnly; SameSite=Strict");
            request->send(response);
        }
        else
        {
            SendStatus(request, 401, "Unauthorized");
        }
    }).addMiddleware(&_loginLimit);

    _server.on("/auth/logout", HTTP_POST, [](AsyncWebServerRequest *request)
    {
        CUserManager::Create()->logout(GetToken(request));
        AsyncWebServerResponse *response = request->beginResponse(200, "application/json", "{\"status\":\"ok\"}");
        response->addHeader("Set-Cookie", "session=; Path=/; Max-Age=0");
        request->send(response);
    });

    _server.on("/auth/status", HTTP_GET, [](AsyncWebServerRequest *request)
    {
        JsonDocument json;
        SessionInfo session;
        json["authenticated"] = CUserManager::Create()->validateSession(GetToken(request), session);
        json["hostname"] = CNetConfig::Create()->Current().hostname; // Also shown on the login page
        if (json["authenticated"])
        {
            json["username"] = session.username;
            json["role"] = CUserManager::Create()->roleToString(session.role);
            json["mustChangePassword"] = session.mustChangePassword;
            json["version"] = FW_VERSION;
        }
        SendJson(request, json);
    });

    // Change its own password, the only thing allowed with the default one
    _server.on("/auth/password", HTTP_POST, [](AsyncWebServerRequest *request)
    {
        SessionInfo session;
        CUserManager* users = CUserManager::Create();
        if (!users->validateSession(GetToken(request), session))
        {
            SendStatus(request, 401, "Unauthorized");
            return;
        }
        if (!users->checkPassword(session.username, Param(request, "current")))
        {
            SendStatus(request, 403, "Wrong password");
            return;
        }
        bool ok = users->updateUserPassword(session.username, Param(request, "password"));
        SendStatus(request, ok ? 200 : 400, "Password refused");
    }).addMiddleware(&_loginLimit);

    _server.on("/admin/users/add", HTTP_POST, [](AsyncWebServerRequest *request)
    {
        if (!Require(request, UserRole::ADMINISTRATOR)) return;
        CUserManager* users = CUserManager::Create();
        bool ok = users->addUser(Param(request, "username"), Param(request, "password"),
            users->stringToRole(Param(request, "role")));
        SendStatus(request, ok ? 200 : 400, "User refused");
    });

    _server.on("/admin/users/delete", HTTP_POST, [](AsyncWebServerRequest *request)
    {
        if (!Require(request, UserRole::ADMINISTRATOR)) return;
        bool ok = CUserManager::Create()->removeUser(Param(request, "username"));
        SendStatus(request, ok ? 200 : 400, "User not removed");
    });

    _server.on("/admin/users", HTTP_GET, [](AsyncWebServerRequest *request)
    {
        if (!Require(request, UserRole::ADMINISTRATOR)) return;
        request->send(200, "application/json", CUserManager::Create()->getUsersJson());
    });

    _server.on("/admin/config/export", HTTP_GET, [](AsyncWebServerRequest *request)
    {
        if (!Require(request, UserRole::ADMINISTRATOR)) return;
        request->send(200, "application/json", CUserManager::Create()->exportConfig());
    });

    _server.on("/admin/config/import", HTTP_POST, [](AsyncWebServerRequest *request)
    {
        if (!Require(request, UserRole::ADMINISTRATOR)) return;
        bool ok = CUserManager::Create()->importConfig(Param(request, "config"));
        SendStatus(request, ok ? 200 : 400, "Invalid configuration");
    });

    _server.on("/admin/diag", HTTP_GET, [](AsyncWebServerRequest *request)
    {
        if (!Require(request, UserRole::ADMINISTRATOR)) return;
        JsonDocument json;
        json["version"] = FW_VERSION;
        json["uptime"] = (uint32_t)(esp_timer_get_time() / 1000000);
        json["reset"] = (int)esp_reset_reason();
        json["maxLoop"] = CApp::Create()->TakeMaxLoop();
        json["freeHeap"] = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
        json["minHeap"] = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL);
        json["rssiOk"] = CRepeater::Create()->IsRssiOk();
        json["txTrips"] = TxGuard::TripCount();
        json["wifi"] = WiFi.RSSI();
        nvs_stats_t nvs = {};
        nvs_get_stats(nullptr, &nvs);
        json["nvs"]["used"] = nvs.used_entries;
        json["nvs"]["total"] = nvs.total_entries;
        json["stream"]["state"] = CStreamer::Create()->StateName();
        json["stream"]["dropped"] = CStreamer::Create()->Dropped();
        SendJson(request, json);
    });

    _server.on("/admin/stream", HTTP_GET, [](AsyncWebServerRequest *request)
    {
        if (!Require(request, UserRole::ADMINISTRATOR)) return;
        CStreamer::Config config = CStreamer::Create()->GetConfig();
        JsonDocument json;
        json["enabled"] = config.enabled;
        json["host"] = config.host;
        json["port"] = config.port;
        json["hasToken"] = !config.token.isEmpty(); // Never sent back
        SendJson(request, json);
    });

    _server.on("/admin/stream", HTTP_POST, [](AsyncWebServerRequest *request)
    {
        if (!Require(request, UserRole::ADMINISTRATOR)) return;
        CStreamer::Config config;
        long port = Param(request, "port").toInt();
        config.enabled = Param(request, "enabled") == "true";
        config.host = Param(request, "host");
        config.port = port > 0 && port < 65536 ? port : 0;
        config.token = Param(request, "token");
        SendStatus(request, CStreamer::Create()->SetConfig(config) ? 200 : 400, "Invalid settings");
    });

    _server.on("/admin/network", HTTP_GET, [](AsyncWebServerRequest *request)
    {
        if (Require(request, UserRole::ADMINISTRATOR)) SendNetwork(request);
    });

    _server.on("/admin/network", HTTP_POST, [](AsyncWebServerRequest *request)
    {
        if (Require(request, UserRole::ADMINISTRATOR)) SaveNetwork(request);
    });

    _server.on("/w3.css",HTTP_GET, [](AsyncWebServerRequest *request)
    {
        request->send(LittleFS, "/web/w3.css", "text/css");
    });

    _server.on("/custom.css",HTTP_GET, [](AsyncWebServerRequest *request)
    {
        request->send(LittleFS, "/web/custom.css", "text/css");
    });

    _server.on("/script.js",HTTP_GET, [](AsyncWebServerRequest *request)
    {
        request->send(LittleFS, "/web/script.js", "text/javascript");
    });

    _server.on("/announces.js",HTTP_GET, [](AsyncWebServerRequest *request)
    {
        request->send(LittleFS, "/web/announces.js", "text/javascript");
    });

    _server.on("/get",HTTP_POST, [this](AsyncWebServerRequest *request)
    {
        if (!Require(request, UserRole::USER)) return;
        if (request->params() < 1)
        {
            request->send(400);
            return;
        }
        String Key = request->getParam(0)->name();
        String Param = request->getParam(0)->value();
        LogDebug("Received get Key = " + Key + " : Value = " + Param);
        for (auto Subcriber : _subscribers)
        {
            if (Subcriber != nullptr)
            {
                String Value = Subcriber->onGet(Key, Param);
                if (!Value.isEmpty())
                {
                    request->send(200,"text/plain", Value); 
                    return;
                }
            }
        }
        request->send(404);
    });

    _server.on("/set",HTTP_POST, [this](AsyncWebServerRequest *request)
    {
        if (!Require(request, UserRole::MODERATOR)) return;
        if (request->params() < 1)
        {
            request->send(400);
            return;
        }
        String Key = request->getParam(0)->name();
        String Param = request->getParam(0)->value();
        LogDebug("Received set Key = " + Key + " : Value = " + Param);
        bool accepted = false;
        for (auto Subcriber : _subscribers)
        {
            if (Subcriber != nullptr && Subcriber->onSet(Key, Param)) accepted = true;
        }
        request->send(accepted ? 200 : 400);
    });

    _initialized = true;
}

/*****************************************************************************/

void CWebServer::Start ()
{
    if (_network->IsPortal())
    {
        StartPortal();
        return;
    }
    // The server itself starts on the first IP address
    const NetSetting& setting = _network->Current();
    WiFi.setAutoReconnect(false); // See WiFiStationDisconnected()
    _log->Message ("Connecting to " + setting.ssid + " ...");
    WiFi.begin(setting.ssid.c_str(), setting.password.c_str(), 0, nullptr, false);

    // With ESP-IDF 6.1.1, the "WPA3 compatible" mode makes some access points fail during the
    // key exchange (reason 17), even with WPA2. Plain WPA2 and WPA3 are still available.
    wifi_config_t config = {};
    if (esp_wifi_get_config(WIFI_IF_STA, &config) == ESP_OK)
    {
        config.sta.disable_wpa3_compatible_mode = 1;
        esp_wifi_set_config(WIFI_IF_STA, &config);
    }
    if (esp_wifi_connect() != ESP_OK) _log->Message ("WiFi Starting Error...", CLog::ERROR);
    WiFi.setSleep(false);
}

/*****************************************************************************/

void CWebServer::RegisterPortal ()
{
    // Nothing else is available there: the password of the portal is public
    _server.on("/setup/networks", HTTP_GET, [](AsyncWebServerRequest *request)
    {
        CNetConfig::Create()->Touch();
        JsonDocument json;
        int16_t count = WiFi.scanComplete();
        if (count == WIFI_SCAN_FAILED || (count >= 0 && request->hasParam("refresh")))
        {
            WiFi.scanDelete();
            WiFi.scanNetworks(true);
            count = WIFI_SCAN_RUNNING;
        }
        json["scanning"] = count < 0;
        JsonArray networks = json["networks"].to<JsonArray>();
        for (int16_t i = 0; i < count; i++)
        {
            JsonObject network = networks.add<JsonObject>();
            network["ssid"] = WiFi.SSID(i);
            network["rssi"] = WiFi.RSSI(i);
            network["open"] = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
        }
        SendJson(request, json);
    });

    _server.on("/setup/status", HTTP_GET, [](AsyncWebServerRequest *request)
    {
        SendNetwork(request);
    });

    _server.on("/setup/save", HTTP_POST, [](AsyncWebServerRequest *request)
    {
        SaveNetwork(request);
    });

    _server.on("/", HTTP_GET, [](AsyncWebServerRequest *request)
    {
        CNetConfig::Create()->Touch();
        request->send(200, "text/html", (const uint8_t*)SETUP_HTML, strlen(SETUP_HTML));
    });

    // Phones look for a known page to detect a portal: lead them to ours
    _server.onNotFound([](AsyncWebServerRequest *request)
    {
        request->redirect("http://" + WiFi.softAPIP().toString() + "/");
    });
}

/*****************************************************************************/

void CWebServer::StartPortal ()
{
    uint8_t mac[6] = {};
    esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
    char name[16];
    snprintf(name, sizeof(name), "HAM-RPT-%02X%02X", mac[4], mac[5]);

    // The station interface is only there to look for networks
    WiFi.setAutoReconnect(false);
    if (!WiFi.mode(WIFI_AP_STA) || !WiFi.softAP(name, PORTAL_PASSWORD))
    {
        _log->Message ("Setup portal Starting Error...", CLog::ERROR);
        return;
    }
    WiFi.AP.enableDhcpCaptivePortal();
    _dns.start();
    _server.begin();
    WiFi.scanNetworks(true);
    _log->Message ("Setup portal: WiFi " + String(name) + ", password " + PORTAL_PASSWORD +
        ", http://" + WiFi.softAPIP().toString());
}

/*****************************************************************************/

void CWebServer::SendNetwork (AsyncWebServerRequest *request)
{
    CNetConfig* network = CNetConfig::Create();
    JsonDocument json;
    json["ssid"] = network->Current().ssid;
    json["hostname"] = network->Current().hostname;
    json["hasPassword"] = !network->Current().password.isEmpty(); // Never sent back
    json["failed"] = network->FailedSsid();
    SendJson(request, json);
}

/*****************************************************************************/

void CWebServer::SaveNetwork (AsyncWebServerRequest *request)
{
    NetSetting setting;
    setting.ssid = Param(request, "ssid");
    setting.password = Param(request, "password");
    setting.hostname = Param(request, "hostname");
    SendStatus(request, CNetConfig::Create()->Try(setting) ? 200 : 400, "Invalid settings");
}

/*****************************************************************************/

CWebServer::~CWebServer ()
{
    _server.end();
}

/*************************************************************************** */
void CWebServer::WiFiStationConnected(WiFiEvent_t event, WiFiEventInfo_t info)
{
    _log->Message ("WiFi connected.");
}

/*************************************************************************** */
void CWebServer::WiFiGotIP(WiFiEvent_t event, WiFiEventInfo_t info)
{
    _connected = true;
    _failures = 0;
    _retryPending = false;
    _log->Message ("IP address: " + WiFi.localIP().toString());
    _log->Message ("Wifi Channel: " + String(WiFi.channel()));
    _network->Confirm();
    // The listening socket survives WiFi losses: start it only once
    if (!_serverStarted)
    {
        _server.begin();
        _serverStarted = true;
        _log->Message ("Server Online.");
        // The mDNS responder also follows the WiFi losses by itself
        const String& hostname = _network->Current().hostname;
        if (MDNS.begin(hostname.c_str()) && MDNS.addService("http", "tcp", 80))
        {
            _log->Message ("Web interface: http://" + hostname + ".local");
        }
        else
        {
            _log->Message ("mDNS Starting Error...", CLog::ERROR);
        }
    }
}

/*************************************************************************** */
void CWebServer::WiFiStationDisconnected(WiFiEvent_t event, WiFiEventInfo_t info)
{
    if (_network->IsPortal()) return;
    uint32_t wait = ReconnectDelayMs(_failures++);
    // Only the first loss is shown, then each try
    if (_connected) _log->Message ("WiFi lost connection. Reason: " + String(info.wifi_sta_disconnected.reason));
    else LogDebug("WiFi connection failed. Reason: " + String(info.wifi_sta_disconnected.reason));
    _connected = false;
    if (_driverRetry)
    {
        // Already done by the driver: a second try at the same time is refused
        _driverRetry = false;
        _failures--;
        return;
    }
    _retryAt = millis() + wait;
    _retryPending = true;
}

/*****************************************************************************/

void CWebServer::_subscribe(CWebServerEvent* pSubscriber)
{
    if (std::find(_subscribers.begin(), _subscribers.end(),pSubscriber) == _subscribers.end())
    {
        _subscribers.push_back(pSubscriber);
    }
}

/*****************************************************************************/

void CWebServer::_unSubscribe(CWebServerEvent* pSubscriber)
{
    _subscribers.erase(std::remove(_subscribers.begin(), _subscribers.end(), pSubscriber), _subscribers.end());
}

/*****************************************************************************/

void CWebServer::OnTimer30S()
{
    // In case a try ends without any event: the next one would never be scheduled
    if (!_network->IsPortal() && !WiFi.isConnected() && !_retryPending && millis() - _lastTry >= 60000)
    {
        _lastTry = millis();
        _log->Message ("WiFi Trying to reconnect...");
        esp_wifi_connect();
    }
}

/*****************************************************************************/

void CWebServer::OnTimer1S()
{
    LogVerbose("Wifi RSSI = " + String(WiFi.RSSI()));
}

/*****************************************************************************/

void CWebServer::OnUpdate()
{
    if (_retryPending && (int32_t)(millis() - _retryAt) >= 0)
    {
        _retryPending = false;
        _lastTry = millis();
        _log->Message ("WiFi Trying to reconnect...");
        // Only queued to the WiFi task: does not wait for the result
        esp_wifi_connect();
    }
    _t1s.Update();
    _t30s.Update();
}

/*****************************************************************************/

String CWebServer::GetToken(AsyncWebServerRequest *request)
{
    if (request->hasHeader("Cookie")) {
        String cookie = request->header("Cookie");
        int start = cookie.indexOf("session=");
        if (start != -1) {
            String token = cookie.substring(start + 8);
            int end = token.indexOf(';');
            if (end != -1) token = token.substring(0, end);
            return token;
        }
    }
    return "";
}

/*****************************************************************************/

String CWebServer::Param(AsyncWebServerRequest *request, const char* pName)
{
    const AsyncWebParameter* param = request->getParam(pName, true);
    return param != nullptr ? param->value() : String();
}

/*****************************************************************************/

void CWebServer::SendJson(AsyncWebServerRequest *request, const JsonDocument& pJson, int pCode)
{
    String output;
    serializeJson(pJson, output);
    request->send(pCode, "application/json", output);
}

/*****************************************************************************/

void CWebServer::SendStatus(AsyncWebServerRequest *request, int pCode, const char* pError)
{
    JsonDocument json;
    json["status"] = pCode == 200 ? "ok" : "error";
    if (pCode != 200) json["message"] = pError;
    SendJson(request, json, pCode);
}

/*****************************************************************************/

int CWebServer::CheckAccess(AsyncWebServerRequest *request, UserRole pRole, const char*& pError)
{
    SessionInfo session;
    if (!CUserManager::Create()->validateSession(GetToken(request), session))
    {
        pError = "Unauthorized";
        return 401;
    }
    if (session.mustChangePassword)
    {
        pError = "Password change required";
        return 403;
    }
    if (session.role < pRole)
    {
        pError = "Forbidden";
        return 403;
    }
    return 200;
}

/*****************************************************************************/

bool CWebServer::Require(AsyncWebServerRequest *request, UserRole pRole)
{
    const char* error = nullptr;
    int code = CheckAccess(request, pRole, error);
    if (code != 200) SendStatus(request, code, error);
    return code == 200;
}

/*****************************************************************************/

void CWebServer::SendPage(AsyncWebServerRequest *request, const char* pPath)
{
    if (LittleFS.exists(pPath)) request->send(LittleFS, pPath, "text/html");
    else request->redirect("/recovery");
}
