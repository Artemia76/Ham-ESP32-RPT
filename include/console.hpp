/**
 * @file console.hpp
 * @author Gianni Peschiutta (F4IKZ)
 * @brief Setup commands on the native USB port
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

#ifndef CONSOLE_HPP
#define CONSOLE_HPP

#include <HWCDC.h>

#include "appevent.hpp"
#include "lineeditor.hpp"
#include "netsetting.hpp"
#include "singleton.hpp"

/**
 * @brief Setup commands on the native USB port of the MCU ("OTG" or "USB" connector)
 * @details The logs stay on the other port (Serial, "TTL" or "UART" connector)
 */
class CConsole : public CSingleTon<CConsole>, CAppEvent
{
    friend class CSingleTon<CConsole>;
protected:
    void OnUpdate ();

private:
    CConsole ();
    ~CConsole ();

    void Execute (const String& pCommand, const String& pArgument);
    void Show ();

    HWCDC _usb;
    CLineEditor _editor;
    NetSetting _draft; // Not saved yet
};

#endif //CONSOLE_HPP
