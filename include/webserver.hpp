/**
 * @file webserver.hpp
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

#ifndef WEBSERVER_HPP
#define WEBSERVER_HPP

#include <DNSServer.h>
#include <ESPAsyncWebServer.h>
#include <atomic>
#include <vector>
#include <WiFi.h>

#include "appevent.hpp"
#include "timer.hpp"
#include "webserverevent.hpp"
#include "log.hpp"
#include "netconfig.hpp"
#include "singleton.hpp"
#include "usermanager.hpp"


/**
 * @brief Container for event clients
 * 
 */
typedef std::vector<CWebServerEvent*> v_WebServerSubscribers;

/**
 * @brief WebServer to serv frontend HTML website 
 * 
 * 
 */
class CWebServer : public CSingleTon<CWebServer>, CAppEvent
{
    friend class CWebServerEvent;
    friend class CSingleTon<CWebServer>;
public:

    /**
     * @brief True once the web interface has been reachable, the setup portal does not count
     */
    bool IsOnline() const { return _serverStarted; }

    /**
     * @brief Connect to the WiFi or open the setup portal, once every module able to answer requests is ready
     */
    void Start();

    /// Value of a POST parameter, empty if missing
    static String Param(AsyncWebServerRequest *request, const char* pName);
    static void SendJson(AsyncWebServerRequest *request, const JsonDocument& pJson, int pCode = 200);
    static void SendStatus(AsyncWebServerRequest *request, int pCode, const char* pError);

    /**
     * @brief Check the session and its role
     * @return 200 if allowed, else the HTTP code to answer and its message
     */
    static int CheckAccess(AsyncWebServerRequest *request, UserRole pRole, const char*& pError);

    /**
     * @brief Check the session and its role, answers the request if refused
     */
    static bool Require(AsyncWebServerRequest *request, UserRole pRole);

protected:

    /**
    * @brief Background Update event 
    * 
    */
    void OnUpdate();

    void WiFiStationConnected(WiFiEvent_t event, WiFiEventInfo_t info);

    void WiFiGotIP(WiFiEvent_t event, WiFiEventInfo_t info);

    void WiFiStationDisconnected(WiFiEvent_t event, WiFiEventInfo_t info);

private:

    /**
     * @brief Construct a new CWebServer object
     * 
     */
    CWebServer ();

    /**
     * @brief Destroy the CWebServer object
     * 
     */
    ~CWebServer ();

    /**
     * @brief Suscribers container for loop event
     * 
     */
    v_WebServerSubscribers _subscribers;

    /**
     * @brief Web Server 
     * 
     */
    AsyncWebServer _server;

    CTimer _t1s;

    CTimer _t30s;

    /**
     * @brief Log Controller
     * 
     */
    CLog* _log;

    CNetConfig* _network;

    // Setup portal: every name leads to it
    DNSServer _dns;

    // Init State
    bool _initialized;
    std::atomic<bool> _serverStarted;

    // WiFi reconnection, spaced out. The driver's own one tries again at once, about every second
    std::atomic<bool> _retryPending{false};
    std::atomic<uint32_t> _retryAt{0};
    uint32_t _failures = 0;    // Event task only
    bool _connected = false;   // Event task only
    bool _driverRetry = true;  // The driver tries once by itself after the first failure: event task only
    uint32_t _lastTry = 0;     // Main loop only
    /**
     * @brief Suscribe to webserver events
     * 
     * @param pSubscriber 
     */
    void _subscribe (CWebServerEvent* pSubscriber);

    /**
     * @brief Unsuscribe to webserver events
     * 
     * @param pSubscriber 
     */
    void _unSubscribe (CWebServerEvent* pSubscriber);
    void OnTimer1S ();
    void OnTimer30S ();
    void RegisterPortal ();
    void StartPortal ();

    /// Network settings, used by the portal and by the system tab
    static void SendNetwork (AsyncWebServerRequest *request);
    static void SaveNetwork (AsyncWebServerRequest *request);

    static String GetToken(AsyncWebServerRequest *request);

    /// Send a page, or the recovery page if the web files are missing
    static void SendPage(AsyncWebServerRequest *request, const char* pPath);

    AsyncRateLimitMiddleware _loginLimit;
};

#endif //WEBSERVER_HPP