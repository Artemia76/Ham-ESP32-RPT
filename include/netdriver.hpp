/**
 * @file netdriver.hpp
 * @author Gianni Peschiutta (F4IKZ)
 * @brief Credentials saved by the WiFi driver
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

#ifndef NETDRIVER_HPP
#define NETDRIVER_HPP

#include "netsetting.hpp"

/**
 * @brief Copy of the credentials kept in NVS by the WiFi driver
 * @details Former firmwares had their credentials compiled in, the driver saved them.
 *          This copy is not updated any more.
 */
namespace NetDriver
{
    /**
     * @brief Start the WiFi, the driver does not save anything from now on
     * @param pSetting If not null, receives the SSID and password of the former firmware
     */
    void Begin (NetSetting* pSetting);

    /// Forget the credentials of the former firmware. The WiFi is stopped.
    void Erase ();
}

#endif //NETDRIVER_HPP
