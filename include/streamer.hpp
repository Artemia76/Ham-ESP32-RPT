/**
 * @file streamer.hpp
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

#ifndef STREAMER_HPP
#define STREAMER_HPP

#include <atomic>
#include <mutex>
#include <Arduino.h>
#include <NetworkClient.h>

#include "appevent.hpp"
#include "audiotap.hpp"
#include "log.hpp"
#include "singleton.hpp"

/**
 * @brief Send one stream to the relay, which serves the listeners
 * @details Runs in its own low priority task on the network core. Nothing here can
 *          delay the audio: see CAudioTap.
 *
 *          Protocol (TCP): "HAMRPT1 <token>\n", answer "OK\n", then frames made of a
 *          type (1 byte), a length (2 bytes, big endian) and data.
 *          Type 'A': mu-law, 22050 Hz, mono. Type 'K': keep alive, empty.
 */
class CStreamer : public CSingleTon<CStreamer>, CAppEvent
{
    friend class CSingleTon<CStreamer>;
public:
    enum State { STOPPED, CONNECTING, CONNECTED, UNREACHABLE, REFUSED };

    struct Config
    {
        bool enabled = false;
        String host;
        uint16_t port = 8010;
        String token;
    };

    /// Start the task, once the network is initialized
    void Start ();

    Config GetConfig ();

    /**
     * @brief Change the settings, an empty token keeps the current one
     * @return false if something is not valid, nothing is changed then
     */
    bool SetConfig (Config pConfig);

    const char* StateName () const;
    uint32_t Dropped () const { return _tap->Dropped(); }

protected:
    /// Write the settings while the repeater is idle
    void OnUpdate ();

private:
    CStreamer ();
    ~CStreamer ();

    void Run ();
    State Connect (NetworkClient& pClient, const Config& pConfig);
    void Stream (NetworkClient& pClient);

    CLog* _log;
    CAudioTap* _tap;
    std::mutex _mutex;
    Config _config;
    bool _dirty;
    std::atomic<uint32_t> _generation; // Incremented when the settings change
    std::atomic<State> _state;
};

#endif //STREAMER_HPP
