/**
 * @file webserverevent.hpp
 * @author Gianni Peschiutta (F4IKZ)
 * @brief HAM-ESP32-RPT
 * @version 0.1
 * @date 2025-09-02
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

#ifndef WEBSERVEREVENT_HPP
#define WEBSERVEREVENT_HPP

#include <Arduino.h>

/**
 * @brief CWebServer declaration to use it has friend class in event abstract class
 * 
 */

class CWebServer;

/**
 * @brief Abstract class for process callback
 * 
 */
class CWebServerEvent
{
friend class CWebServer;
public:
    /**
     * @brief Construct a new CWebServerEvent object
     * 
     * @param pWebServer 
     */
    CWebServerEvent();

    /**
     * @brief Destroy the CWebServerEvent object
     * 
     */
    ~CWebServerEvent();

protected:
    /**
     * @brief Process POST HTTP "Get" CommandEvent Callback
     * 
     * @param pCommand 
     * @param pData 
     * @return String 
     */
virtual String onGet(const String& pCommand, const String& pData)=0;

    /**
     * @brief Process POST HTTP "Set" CommandEvent Callback
     * 
     * @param pCommand 
     * @param pData 
     * @return false if the command is unknown or its value is not valid
     */
virtual bool onSet(const String& pCommand, const String& pData)=0;

private:
    /**
     * @brief Store event controller
     * 
     */
    CWebServer*  _webServer;
};

#endif //WEBSERVEREVENT_HPP