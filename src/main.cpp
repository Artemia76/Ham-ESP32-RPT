/**
 * @file main.cpp
 * @author Gianni Peschiutta (F4IKZ)
 * @brief HAM-ESP32-RPT
 * @version 0.1
 * @date 2025-02-13
 * 
 * @copyright Copyright (c) 2025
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

#include <Arduino.h>
#include "webserver.hpp"
#include "app.hpp"
#include "audio.hpp"
#include "repeater.hpp"
#include "streamer.hpp"
#include "txguard.hpp"
#include "usermanager.hpp"

CApp* Application;

/**
 * @brief Initialize MCU
 * 
 */
void setup(void)
{
  TxGuard::Init(); // Transmitter off before anything else
  delay(5000);
  Application = CApp::Create();
  CRepeater::Create();
  CUserManager::Create();
  CStreamer::Create();
  CWebServer::Create()->Start();
  CStreamer::Create()->Start();
  TxGuard::Start();
}

/**
 * @brief Main loop of MCU
 * 
 */
void loop()
{
  Application->Loop();
}