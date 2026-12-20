/**
 * @file logic.hpp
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

#ifndef LOGIC_HPP
#define LOGIC_HPP

#include <Preferences.h>
#include <INA219.h>
#include <atomic>
#include <mutex>

#include "log.hpp"
#include "appevent.hpp"
#include "timer.hpp"
#include "singleton.hpp"
#include "audio.hpp"
#include "announces.hpp"
#include "rssi.hpp"
#include "webserverevent.hpp"
#include "audiotap.hpp"
#include "setting.hpp"
#include "txguard.hpp"

// I/O PINs
#define RX_LED 15
#define TX_LED 14
#define ANNONCE_BTN 11

// RSSI and carrier detection
#define RSSI_PERIOD_MS 20    // INA219 reading period
#define CD_ON_DELAY_MS 40    // Carrier seen during this time before opening
#define CD_OFF_DELAY_MS 150  // Carrier lost during this time before closing
#define INA219_MAX_ERRORS 3  // Consecutive errors before considering it lost
#define INA219_RETRY_MS 5000

// Delay before giving up waiting for the end of the 1750 Hz call
#define START_TX_TIMEOUT_S 30

/**
 * @brief Sequence step of repeater Grafcet
 * 
 */
enum Steps
{
    IDLE,
    START_TX,
    ANNONCE_DEB,
    REPEATER,
    ANNONCE_FIN,
    END_TX
};

class CRepeater : public CSingleTon<CRepeater>, CAppEvent, CWebServerEvent
{
    friend class CSingleTon<CRepeater>;
public:

    void Actions (const Steps& pStep);

    /**
     * @brief True if the transmitter is off and no sequence is running
     */
    bool IsIdle () const { return _step == IDLE; }

    /**
     * @brief True if the RSSI is readable
     */
    bool IsRssiOk () const { return _ina219_ok; }

    /**
     * @brief S-meter of the received signal (0 to 13, above 9: S9+10 dB steps), any task
     */
    int GetS () const { return _publicS; }

    /**
     * @brief True if a carrier is received, any task
     */
    bool IsCarrier () const { return _CD; }

    /**
     * @brief Stop the repeater during an update or a change of the announces
     * @return false if it is transmitting or already stopped, nothing is changed then
     */
    bool EnterMaintenance ();
    void LeaveMaintenance ();

    /**
     * @brief Release the transmitter, then restart the MCU one second later
     * @param pWait The main loop must not wait: it is the one which reads the commands
     * @return false if the request could not be sent
     */
    bool RequestRestart (TickType_t pWait = portMAX_DELAY);

protected:

    /**
    * @brief Event from web server on GET command
    * 
    * @param pCommand 
    * @return String 
    */
    String onGet(const String& pCommand, const String& pData);

    /**
    * @brief Event from web server on POST command
    * 
    * @param pCommand 
    * @param pData 
    * @return false if the command is refused
    * @details Called from the network task: the command is only queued, the
    *          main loop applies it
    */
    bool onSet(const String& pCommand, const String& pData);
  
    /**
     * @brief Background Update event 
     * 
     */
    void OnUpdate();

private:
    /**
     * @brief Construct a new CRepeater object
     * 
     */
    CRepeater ();

    /**
     * @brief Destroy the CRepeater object
     * 
     */
    ~CRepeater ();

    /**
     * @brief Current step of repeater sequence
     * 
     */
    std::atomic<Steps> _step;

    /**
     * @brief Previous step of repeater sequence
     * 
     */
    Steps _lastStep;

    CLog* _log;
    CAudio* _audio;
    CAnnounces* _announces;
    uint8_t _counter;
    CTimer _t1s;
    CTimer _t500ms;
    CTimer _tRSSI;
    INA219 _ina219;
    int _lastState;
    int _currentState;
    RSSIData _RSSI;
    int _TOT;
    int _TOT_Counter;
    float _StartVol;
    float _RBVol;
    float _EndVol;
    bool _lastCD;
    std::atomic<bool> _CD;
    std::atomic<int> _publicS{0}; // Copy of _RSSI.S for the other tasks
    bool _playingRogerBeep;
    int _squelch;
    bool _HalfSecondBlink;
    std::atomic<bool> _ina219_ok;
    uint8_t _ina219_errors;
    uint32_t _ina219_retry;
    uint32_t _cdSince;
    QueueHandle_t _commands;
    bool _dirty;
    uint32_t _dirtySince;
    bool _restart;
    bool _maintenance;
    uint32_t _restartAt;
    float _mag;
    CRSSI _rssi2signal;
    Preferences _config;
    bool _enabled;
    std::recursive_mutex _mutex;

    void OnTimer1S ();
    void OnTimer500ms ();

    /// Read the RSSI and update the carrier detection
    void OnTimerRSSI ();

    /// Apply a command, from the main loop only
    void Apply (const Setting& pSetting);

    /// Write the settings in flash, freezes both cores for some ms
    void SaveConfig ();
};

 #endif