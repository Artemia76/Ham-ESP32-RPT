/**
 * @file txguard.hpp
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

#ifndef TXGUARD_HPP
#define TXGUARD_HPP

#include <Arduino.h>

#define PTT 12

/**
 * @brief Only owner of the PTT pin
 * @details A periodic esp_timer, independent from the main loop, releases the
 *          PTT if the loop stops giving signs of life. The task watchdog then
 *          restarts the MCU.
 */
namespace TxGuard
{
    /// Drive the PTT low, to be called first in setup()
    void Init();

    /// Start the surveillance and the loop watchdog, at the end of setup()
    void Start();

    /// Sign of life from the main loop
    void Heartbeat();

    /// Key or release the transmitter
    void SetPTT(bool pOn);

    /// True while transmitting, readable from any task
    bool IsPTT();

    /// True once after the guard had to release the PTT
    bool TakeTripped();

    /// Number of times the guard released the PTT since boot
    uint32_t TripCount();
}

#endif //TXGUARD_HPP
