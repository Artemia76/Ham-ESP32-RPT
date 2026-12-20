/**
 * @file netdriver.cpp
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

#include <WiFi.h>
#include <esp_wifi.h>

#include "netdriver.hpp"

/*****************************************************************************/

void NetDriver::Begin (NetSetting* pSetting)
{
    if (pSetting == nullptr)
    {
        WiFi.persistent(false);
        return;
    }

    // The host name is only read when the station interface starts
    WiFi.setHostname(pSetting->hostname.c_str());
    if (!WiFi.mode(WIFI_STA)) return;
    wifi_config_t config = {};
    if (esp_wifi_get_config(WIFI_IF_STA, &config) == ESP_OK)
    {
        // No final zero if the whole field is used
        char text[sizeof(config.sta.password) + 1] = {};
        memcpy(text, config.sta.ssid, sizeof(config.sta.ssid));
        pSetting->ssid = text;
        memset(text, 0, sizeof(text));
        memcpy(text, config.sta.password, sizeof(config.sta.password));
        pSetting->password = text;
    }
    esp_wifi_set_storage(WIFI_STORAGE_RAM);
}

/*****************************************************************************/

void NetDriver::Erase ()
{
    esp_wifi_stop();
    esp_wifi_set_storage(WIFI_STORAGE_FLASH);
    esp_wifi_restore();
}
