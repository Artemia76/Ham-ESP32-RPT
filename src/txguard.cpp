/**
 * @file txguard.cpp
 * @author Gianni Peschiutta (F4IKZ)
 * @brief Transmitter safety, independent from the main loop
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

#include <atomic>
#include <driver/gpio.h>
#include <esp_timer.h>

#include "txguard.hpp"

namespace
{
    constexpr uint32_t CHECK_PERIOD_US = 250000; // Surveillance period
    constexpr uint32_t STALL_MS = 1500;          // Cut within 2 s, check period included

    std::atomic<uint32_t> _lastBeat{0};
    std::atomic<bool> _ptt{false};
    std::atomic<bool> _tripped{false};
    std::atomic<uint32_t> _trips{0};

    void check(void*)
    {
        if (!_ptt) return;
        if (millis() - _lastBeat < STALL_MS) return;
        digitalWrite(PTT, LOW);
        _ptt = false;
        _tripped = true;
        _trips++;
    }
}

/*****************************************************************************/

void TxGuard::Init()
{
    // Level set before the output is enabled: digitalWrite() refuses a pin not configured yet
    gpio_set_level((gpio_num_t)PTT, 0);
    pinMode(PTT, OUTPUT);
    digitalWrite(PTT, LOW);
}

/*****************************************************************************/

void TxGuard::Start()
{
    Heartbeat();
    esp_timer_create_args_t args = {};
    args.callback = check;
    args.name = "txguard";
    esp_timer_handle_t timer = nullptr;
    ESP_ERROR_CHECK(esp_timer_create(&args, &timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(timer, CHECK_PERIOD_US));
    enableLoopWDT();
}

/*****************************************************************************/

void TxGuard::Heartbeat()
{
    _lastBeat = millis();
}

/*****************************************************************************/

void TxGuard::SetPTT(bool pOn)
{
    digitalWrite(PTT, pOn ? HIGH : LOW);
    _ptt = pOn;
}

/*****************************************************************************/

bool TxGuard::IsPTT()
{
    return _ptt;
}

/*****************************************************************************/

bool TxGuard::TakeTripped()
{
    return _tripped.exchange(false);
}

/*****************************************************************************/

uint32_t TxGuard::TripCount()
{
    return _trips;
}
