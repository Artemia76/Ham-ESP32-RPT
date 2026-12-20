/**
 * @file streamer.cpp
 * @author Gianni Peschiutta (F4IKZ)
 * @brief Send the transmitted audio to a relay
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

#include <Preferences.h>
#include <WiFi.h>

#include "streamer.hpp"
#include "audio.hpp"
#include "repeater.hpp"
#include "ulaw.hpp"

constexpr uint32_t CONNECT_TIMEOUT_MS = 5000;
constexpr uint32_t KEEP_ALIVE_MS = 5000;
constexpr uint32_t RETRY_MIN_MS = 5000;
constexpr uint32_t RETRY_MAX_MS = 60000;
constexpr uint32_t STATUS_MS = 2000;   // State of the repeater sent at least this often
constexpr uint32_t READ_WAIT_MS = 250; // Delay of a state change when nothing is transmitted

/*****************************************************************************/

CStreamer::CStreamer () :
    _dirty(false),
    _generation(0),
    _state(STOPPED)
{
    _log = CLog::Create();
    _tap = CAudioTap::Create();

    Preferences storage;
    if (storage.begin("stream", true))
    {
        _config.enabled = storage.getBool("enabled", false);
        _config.host = storage.getString("host", "");
        _config.port = storage.getUShort("port", 8010);
        _config.token = storage.getString("token", "");
        storage.end();
    }
}

/*****************************************************************************/

CStreamer::~CStreamer ()
{
}

/*****************************************************************************/

void CStreamer::Start ()
{
    // Core 0 with the network, lower priority than WiFi and web server
    if (xTaskCreatePinnedToCore([](void* self) { static_cast<CStreamer*>(self)->Run(); },
        "streamer", 6144, this, 1, nullptr, 0) != pdPASS)
    {
        _log->Message("Unable to start the streaming", CLog::ERROR);
    }
}

/*****************************************************************************/

CStreamer::Config CStreamer::GetConfig ()
{
    std::lock_guard<std::mutex> lock(_mutex);
    return _config;
}

/*****************************************************************************/

bool CStreamer::SetConfig (Config pConfig)
{
    std::lock_guard<std::mutex> lock(_mutex);
    if (pConfig.token.isEmpty()) pConfig.token = _config.token;

    if (pConfig.port == 0 || pConfig.host.length() > 64 || pConfig.token.length() > 64) return false;
    for (char c : pConfig.host) if (!isalnum((unsigned char)c) && c != '.' && c != '-') return false;
    for (char c : pConfig.token) if (c <= ' ' || c > '~') return false;
    if (pConfig.enabled && (pConfig.host.isEmpty() || pConfig.token.length() < 16)) return false;

    _config = pConfig;
    _dirty = true;
    _generation++;
    return true;
}

/*****************************************************************************/

const char* CStreamer::StateName () const
{
    switch (_state)
    {
        case STOPPED:    return "disabled";
        case CONNECTING:  return "connecting";
        case CONNECTED:   return "connected";
        case UNREACHABLE: return "unreachable";
        case REFUSED:     return "refused";
    }
    return "";
}

/*****************************************************************************/

void CStreamer::OnUpdate ()
{
    if (!CRepeater::Create()->IsIdle()) return;
    std::lock_guard<std::mutex> lock(_mutex);
    if (!_dirty) return;
    _dirty = false;

    Preferences storage;
    if (!storage.begin("stream", false))
    {
        _log->Message("Failed to save the streaming settings", CLog::ERROR);
        return;
    }
    storage.putBool("enabled", _config.enabled);
    storage.putString("host", _config.host);
    storage.putUShort("port", _config.port);
    storage.putString("token", _config.token);
    storage.end();
}

/*****************************************************************************/

void CStreamer::Run ()
{
    uint32_t retry = RETRY_MIN_MS;
    for (;;)
    {
        uint32_t generation = _generation;
        Config config = GetConfig();
        if (!config.enabled)
        {
            _state = STOPPED;
            delay(500);
            continue;
        }
        if (!WiFi.isConnected())
        {
            _state = UNREACHABLE;
            delay(500);
            continue;
        }

        _state = CONNECTING;
        NetworkClient client;
        State result = Connect(client, config);
        if (result == CONNECTED)
        {
            _log->Message("Streaming connected to the relay");
            _state = CONNECTED;
            retry = RETRY_MIN_MS;
            Stream(client);
            result = UNREACHABLE;
        }
        client.stop();
        _state = result;

        // Wait longer and longer, unless the settings change
        for (uint32_t waited = 0; waited < retry && generation == _generation; waited += 100) delay(100);
        retry = generation == _generation ? min(retry * 2, RETRY_MAX_MS) : RETRY_MIN_MS;
    }
}

/*****************************************************************************/

CStreamer::State CStreamer::Connect (NetworkClient& pClient, const Config& pConfig)
{
    if (!pClient.connect(pConfig.host.c_str(), pConfig.port, CONNECT_TIMEOUT_MS)) return UNREACHABLE;
    pClient.setNoDelay(true);
    // Version 2 adds the state frames: an older relay refuses it
    pClient.print("HAMRPT2 " + pConfig.token + "\n");

    char answer[3] = {};
    size_t received = 0;
    for (uint32_t start = millis(); received < sizeof(answer) && millis() - start < CONNECT_TIMEOUT_MS;)
    {
        if (pClient.available()) answer[received++] = pClient.read();
        else if (!pClient.connected()) break;
        else delay(10);
    }
    return received == 3 && memcmp(answer, "OK\n", 3) == 0 ? CONNECTED : REFUSED;
}

/*****************************************************************************/

void CStreamer::Stream (NetworkClient& pClient)
{
    constexpr size_t SAMPLES = 512;
    static int16_t samples[SAMPLES];  // One task only
    static uint8_t frame[3 + SAMPLES];

    uint32_t generation = _generation;
    uint32_t lastSent = millis();
    uint32_t statusSent = 0;
    uint8_t status[5] = {'S', 0, 2, 0xFF, 0xFF}; // S-meter, then bit 0: RX, bit 1: TX
    CRepeater* repeater = CRepeater::Create();

    // Forget what was recorded before the connection was lost
    while (_tap->Read((uint8_t*)samples, sizeof(samples), 0) > 0) {}
    _tap->SetListening(true);

    while (generation == _generation)
    {
        size_t count = _tap->Read((uint8_t*)samples, sizeof(samples), READ_WAIT_MS) / 2;

        // State of the repeater for the public page: when it changes, and regularly
        uint8_t s = (uint8_t)constrain(repeater->GetS(), 0, 255);
        uint8_t flags = (repeater->IsCarrier() ? 1 : 0) | (TxGuard::IsPTT() ? 2 : 0);
        if (s != status[3] || flags != status[4] || millis() - statusSent >= STATUS_MS)
        {
            status[3] = s;
            status[4] = flags;
            if (pClient.write(status, sizeof(status)) != sizeof(status)) break;
            statusSent = lastSent = millis();
        }
        if (count == 0 && millis() - lastSent < KEEP_ALIVE_MS)
        {
            if (!pClient.connected()) break;
            continue;
        }

        frame[0] = count > 0 ? 'A' : 'K';
        frame[1] = count >> 8;
        frame[2] = count & 0xFF;
        for (size_t i = 0; i < count; i++) frame[3 + i] = EncodeUlaw(samples[i]);
        if (pClient.write(frame, 3 + count) != 3 + count) break;
        lastSent = millis();
    }
    _tap->SetListening(false);
}
