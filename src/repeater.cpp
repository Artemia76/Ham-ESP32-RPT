/**
 * @file repeater.cpp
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

#include <ArduinoJson.h>

#include "repeater.hpp"

CRepeater::CRepeater() :
    _enabled(true),
    _step(IDLE),
    _lastStep(IDLE),
    _counter(0),
    _lastState(HIGH),
    _currentState(HIGH),
    _CD(false),
    _playingRogerBeep(false),
    _TOT(180),
    _TOT_Counter(0),
    _StartVol(1.0),
    _RBVol(1.0),
    _EndVol(1.0),
    _HalfSecondBlink(false),
    _squelch(6),
    _ina219(0x40),
    _ina219_ok(false),
    _t1s(1000,std::bind(&CRepeater::OnTimer1S,this)),
    _t500ms(500,std::bind(&CRepeater::OnTimer500ms,this)),
    _tRSSI(RSSI_PERIOD_MS,std::bind(&CRepeater::OnTimerRSSI,this)),
    _ina219_errors(0),
    _ina219_retry(0),
    _cdSince(0),
    _dirty(false),
    _dirtySince(0),
    _restart(false),
    _maintenance(false),
    _restartAt(0)

{
  _log = CLog::Create();
  _log->Message("Starting Repeater... ");
  _commands = xQueueCreate(16, sizeof(Setting));

  _audio = CAudio::Create();
  _announces = CAnnounces::Create();
  _mag = _audio->Get1750Threshold();
  _lastCD = _CD;

  //
  // Setting I/O
  //
  pinMode(RX_LED, OUTPUT);
  pinMode(TX_LED, OUTPUT);
  pinMode(ANNONCE_BTN, INPUT_PULLUP);
  
  // Initialize the INA219.
  // By default the initialization will use the largest range (32V, 2A).  However
  // you can call a setCalibration function to change this range (see comments).
  Wire.begin();
  Wire.setTimeOut(10); // Do not hold the audio loop if the bus is stuck
  if (! _ina219.begin())
  {
    _log->Message("Failed to find INA219 chip SDA="+ String(SDA) + " SDL=" +String(SCL));
  }
  else
  {
    _ina219_ok=true;
    _RSSI = _rssi2signal.getByVoltage(_ina219.getBusVoltage());
  }

  // Load Config
  _config.begin("repeater",false);
  _enabled = _config.getBool("Enabled",true);
  _squelch = Clamp(_config.getInt("Squelch",6), SQUELCH_MIN, SQUELCH_MAX);
  _TOT = Clamp(_config.getInt("TOT",180), TOT_MIN, TOT_MAX);
  _StartVol = _config.getFloat("StartVol",1.0);
  _RBVol = _config.getFloat("RBVol",1.0);
  _EndVol = _config.getFloat("EndVol",1.0);
  Actions(IDLE);
  _log->Message("OK");
}

/*****************************************************************************/

CRepeater::~CRepeater()
{
  _config.end();
}

/*****************************************************************************/

void CRepeater::OnTimer500ms()
{
  // Animate Green leds
  // If Carriage Detect in IDLE mode , we blink Green Led
  if (_step==IDLE)
  {
    if (_CD && _step==IDLE)
    {
      digitalWrite(RX_LED, _HalfSecondBlink);
    }
    else
    {
      digitalWrite(RX_LED, HIGH);
    }
    digitalWrite(TX_LED, LOW);
  }
  //if Carriage not detected during Repeater active, we blink Red led
  else
  {
    if (!_CD || _step==ANNONCE_FIN)
    {
      digitalWrite(TX_LED, _HalfSecondBlink);
    }
    else
    {
      digitalWrite(TX_LED, HIGH);
    }
    digitalWrite(RX_LED, LOW);
  }
  _HalfSecondBlink = !_HalfSecondBlink;
}

/*****************************************************************************/

void CRepeater::OnTimer1S()
{
  if (!_enabled) return;
  //Grafcet
  switch (_step)
  {
    case IDLE:
    {
      // Left as soon as a call is detected, see OnUpdate()
      break;
    }
    case START_TX:
    {
      if (!_audio->Is1750Detected() && !_CD)
      {
        Actions(ANNONCE_DEB);
      }
      else if (++_counter >= START_TX_TIMEOUT_S)
      {
        _log->Message("Carrier still present, call cancelled");
        Actions(IDLE);
      }
      break;
    }
    case ANNONCE_DEB:
    {
      if (!_audio->IsPlaying())
      {
        Actions(REPEATER);
      }
      break;
    }
    case REPEATER:
    {
      if (! _CD) _counter ++;
      else _counter = 0;
      _TOT_Counter++;

      if ((_counter > 10) || (_TOT_Counter >= _TOT))
      {
        Actions(ANNONCE_FIN);
      }
      break;
    }
    case ANNONCE_FIN:
    {
      if (!_audio->IsPlaying())
      {
        Actions(END_TX);
      }
      break;
    }
    case END_TX:
    {
      _counter++;
      if (_counter > 1)
      {
        Actions(IDLE);
      }
    }
  }

  LogVerbose("RSSI dBm = " + String(_RSSI.dBm) +
    " RSSI S = " +String(_RSSI.S) +
    " RSSI V = " +String(_RSSI.V) +
    " TOT Timer = " + String(_TOT_Counter) +
    " Squelch = " + String(_squelch));

#if defined(LOG_VERBOSE)
  CToneDetector tone = _audio->Get1750Tone();
  LogVerbose("Tone Freq = " + String(tone.Frequency()) +
    " Purity = " + String(tone.Purity()) +
    " Level = " + String(tone.Level()) +
    " Detected = " + String((int)tone.Detected()));
#endif
}

/*****************************************************************************/

void CRepeater::Actions(const Steps& pStep)
{
  std::lock_guard<std::recursive_mutex> lock(_mutex);
  _counter = 0;
  if (!_enabled) return;
  if (_maintenance && pStep != IDLE) return;
  switch (pStep)
  {
    case IDLE:
    {
      _log->Message("IDLE");
      _audio->SetVolume(0,0.0);
      _audio->SetVolume(2,0.0);
      TxGuard::SetPTT(false);
      CAudioTap::Create()->SetTransmitting(false);
      break;
    }
    case START_TX:
    {
      //Wait operator release PTT and 1750 Hz
      _log->Message("Wait CD release to TX");
      break;
    }
    case ANNONCE_DEB:
    {
      _log->Message("Start Message");
      // switch to TX
      TxGuard::SetPTT(true);
      CAudioTap::Create()->SetTransmitting(true);
      //mute input sound still playing welcome
      _audio->SetVolume(0,0.0);
      if ( _audio->IsCTCSSEnabled()) _audio->SetVolume(2,CTCSS_LVL);
      _audio->Play(_announces->Path(CAnnounces::START), _StartVol);
      break;
    }
    case REPEATER:
    {
      _log->Message("Repeater");
      _lastCD = _CD;
      if (_CD)
        _audio->SetVolume(0,1.0);
      else 
        _audio->SetVolume(0,0.0);
      if (_audio->IsCTCSSEnabled()) _audio->SetVolume(2,CTCSS_LVL);
      _TOT_Counter = 0;
      break;
    }
    case ANNONCE_FIN:
    {
      _log->Message("End Message");
      // Mute repeater
      _audio->SetVolume(0,0.0);
      // If CTCSS is enabled, we enable the osc synth
      if (_audio->IsCTCSSEnabled()) _audio->SetVolume(2,CTCSS_LVL);
      // Play the end message
      _audio->Play(_announces->Path(CAnnounces::END), _EndVol);
      break;
    }
    case END_TX:
    {
      _log->Message("End TX");
      break;
    }
  }
  _step = pStep;
}

/*****************************************************************************/

void CRepeater::OnUpdate()
{
  std::lock_guard<std::recursive_mutex> lock(_mutex);

  if (TxGuard::TakeTripped())
  {
    _log->Message("Main loop was stalled, transmitter released", CLog::ERROR);
    Actions(IDLE);
  }

  // Commands from the web interface
  Setting setting;
  while (xQueueReceive(_commands, &setting, 0) == pdTRUE) Apply(setting);

  if (_restart && (int32_t)(millis() - _restartAt) >= 0)
  {
    ESP.restart();
  }

  // Flash writes freeze both cores: wait to be off the air and for the end of changes
  if (_dirty && _step == IDLE && millis() - _dirtySince >= 1000) SaveConfig();

  _tRSSI.Update();

  if (_enabled)
  {
    // Manual trig Repeater through button
    _currentState = digitalRead(ANNONCE_BTN);
    if (_lastState == LOW && _currentState == HIGH)
    {
      Actions(START_TX);
    }
    _lastState = _currentState;

    // 1750 Hz call: checked in each loop, not to miss a short one
    if (_step == IDLE && _CD && _audio->Is1750Detected())
    {
      Actions(START_TX);
    }
    
    // Carriage Detect Management
    if (_CD != _lastCD)
    {
      // only work when repeater active
      if (_step == REPEATER)
      {
        // If lose Carriage , enable repeating else mute the input
        if (!_CD)
        {
          _audio->SetVolume(0,0.0);
          // If last repeating during more than 3 Sec, play RogerBeep
          if ((!_audio->IsPlaying())&&(_TOT_Counter >=3))
          {
              _audio->Play(_announces->Path(CAnnounces::BEEP), _RBVol);
          }
          _TOT_Counter = 0;
        }
        else
        {
          _audio->SetVolume(0,1.0);
        }
      }
      _lastCD = _CD;
    }
  }
  else
  {
    if (_step != IDLE)
    {
      _step = IDLE;
    }
  }
  _t1s.Update();
  _t500ms.Update();

}

/*****************************************************************************/

String CRepeater::onGet(const String& pCommand, const String& pData)
{
  // Network task: the main loop needs _mutex, only hold it to copy the values
  if (pCommand == "RSSI") return String(GetS());

  JsonDocument json;
  if (pCommand == "Tone")
  {
    CToneDetector tone = _audio->Get1750Tone();
    json["freq"] = (int)lroundf(tone.Frequency());
    json["purity"] = (int)lroundf(tone.Purity() * 100.0f);
    json["level"] = (int)lroundf(tone.Level());
    json["detected"] = tone.Detected();
  }
  else if (pCommand == "Config")
  {
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    json["state"] =  _enabled;
    json["squelch"] = _squelch;
    json["tot"] = _TOT;
    json["mag"] = _mag;
    json["StartVol"] = (int)(_StartVol*100.0);
    json["RBVol"] = (int)(_RBVol*100.0);
    json["EndVol"] = (int)(_EndVol*100.0);
  }
  else return "";

  String result;
  serializeJson(json, result);
  return result;
}

/*****************************************************************************/

bool CRepeater::onSet(const String& pCommand, const String& pData)
{
  Setting setting;
  if (!ParseSetting(pCommand.c_str(), pData.c_str(), setting)) return false;
  return xQueueSend(_commands, &setting, 0) == pdTRUE;
}

/*****************************************************************************/

void CRepeater::Apply(const Setting& pSetting)
{
  switch (pSetting.id)
  {
    case Setting::ENABLE:
    {
      // Actions() is ignored when disabled: go to IDLE before
      if (!pSetting.value) Actions(IDLE);
      _enabled = pSetting.value;
      break;
    }
    case Setting::SQUELCH:
    {
      _squelch = pSetting.value;
      break;
    }
    case Setting::MAG:
    {
      _mag = pSetting.value;
      _audio->Set1750Threshold(_mag);
      break;
    }
    case Setting::TOT:
    {
      _TOT = pSetting.value;
      break;
    }
    case Setting::START_VOL:
    {
      _StartVol = pSetting.value / 100.0f;
      break;
    }
    case Setting::RB_VOL:
    {
      _RBVol = pSetting.value / 100.0f;
      break;
    }
    case Setting::END_VOL:
    {
      _EndVol = pSetting.value / 100.0f;
      break;
    }
    case Setting::TEST:
    {
      Actions(START_TX);
      return;
    }
    case Setting::RESTART:
    {
      // Release the transmitter and let the HTTP answer go before restarting
      Actions(IDLE);
      if (_dirty) SaveConfig();
      _enabled = false;
      _restart = true;
      _restartAt = millis() + 1000;
      return;
    }
  }
  LogDebug("Setting " + String((int)pSetting.id) + " = " + String(pSetting.value));
  _dirty = true;
  _dirtySince = millis();
}

/*****************************************************************************/

bool CRepeater::EnterMaintenance()
{
  std::lock_guard<std::recursive_mutex> lock(_mutex);
  if (_step != IDLE || _restart || _maintenance) return false;
  _maintenance = true;
  TxGuard::SetPTT(false);
  return true;
}

/*****************************************************************************/

void CRepeater::LeaveMaintenance()
{
  std::lock_guard<std::recursive_mutex> lock(_mutex);
  _maintenance = false;
}

/*****************************************************************************/

bool CRepeater::RequestRestart(TickType_t pWait)
{
  Setting setting = {Setting::RESTART, 1};
  return xQueueSend(_commands, &setting, pWait) == pdTRUE;
}

/*****************************************************************************/

void CRepeater::SaveConfig()
{
  // NVS skips the values which did not change
  _config.putBool("Enabled", _enabled);
  _config.putInt("Squelch", _squelch);
  _config.putInt("TOT", _TOT);
  _config.putFloat("StartVol", _StartVol);
  _config.putFloat("RBVol", _RBVol);
  _config.putFloat("EndVol", _EndVol);
  _audio->Save1750Threshold();
  _dirty = false;
}

/*****************************************************************************/

void CRepeater::OnTimerRSSI()
{
  if (_ina219_ok)
  {
    float voltage = _ina219.getBusVoltage();
    if (_ina219.getLastError() == 0)
    {
      _ina219_errors = 0;
      _RSSI = _rssi2signal.getByVoltage(voltage);
    }
    else if (++_ina219_errors >= INA219_MAX_ERRORS)
    {
      _log->Message("INA219 lost, carrier detection disabled", CLog::ERROR);
      _ina219_ok = false;
      _ina219_retry = millis();
      _RSSI = RSSIData();
    }
  }
  else if (millis() - _ina219_retry >= INA219_RETRY_MS)
  {
    _ina219_retry = millis();
    _ina219_errors = 0;
    _ina219_ok = _ina219.begin();
    if (_ina219_ok) _log->Message("INA219 found");
  }

  _publicS = _RSSI.S;

  // Carriage Detect changes only if the level is stable
  bool carrier = (_RSSI.S >= _squelch);
  if (carrier == _CD)
  {
    _cdSince = millis();
  }
  else if (millis() - _cdSince >= (carrier ? CD_ON_DELAY_MS : CD_OFF_DELAY_MS))
  {
    _CD = carrier;
    _cdSince = millis();
  }
}
