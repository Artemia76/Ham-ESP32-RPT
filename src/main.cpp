/**
 * @file main.cpp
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

#include <Arduino.h>
#include "webserver.hpp"
#include "app.hpp"
#include "audio.hpp"
#include "console.hpp"
#include "netconfig.hpp"
#include "repeater.hpp"
#include "streamer.hpp"
#include "txguard.hpp"
#include "usermanager.hpp"

CApp* Application;

/**
 * @brief Startup delay, during which the button may be held to open the setup portal
 * @return true if the button was held, it is released then
 */
static bool IsSetupRequested()
{
  constexpr int STEP_MS = 50;
  pinMode(ANNONCE_BTN, INPUT_PULLUP);
  int held = 0;
  for (int i = 0; i < 5000 / STEP_MS; i++)
  {
    delay(STEP_MS);
    held = digitalRead(ANNONCE_BTN) == LOW ? held + 1 : 0;
  }
  // Not after a software restart: a stuck button would open the portal again and again
  esp_reset_reason_t reason = esp_reset_reason();
  if ((reason != ESP_RST_POWERON && reason != ESP_RST_EXT) || held < 3000 / STEP_MS) return false;

  // Both LEDs: the button can be released. The repeater would take a later release for a call
  pinMode(RX_LED, OUTPUT);
  pinMode(TX_LED, OUTPUT);
  digitalWrite(RX_LED, HIGH);
  digitalWrite(TX_LED, HIGH);
  for (int i = 0; i < 30000 / STEP_MS && digitalRead(ANNONCE_BTN) == LOW; i++) delay(STEP_MS);
  delay(STEP_MS);
  return true;
}

/**
 * @brief Initialize MCU
 * 
 */
void setup(void)
{
  TxGuard::Init(); // Transmitter off before anything else
  bool portal = IsSetupRequested();
  Application = CApp::Create();
  CRepeater::Create();
  CUserManager::Create();
  if (portal) CNetConfig::Create()->OpenPortal();
  CStreamer::Create();
  CWebServer::Create()->Start();
  CStreamer::Create()->Start();
  CConsole::Create();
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