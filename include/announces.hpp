/**
 * @file announces.hpp
 * @author Gianni Peschiutta (F4IKZ)
 * @brief HAM-ESP32-RPT
 * @version 0.1
 * @date 2026-12-20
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

#ifndef ANNOUNCES_HPP
#define ANNOUNCES_HPP

#include <ESPAsyncWebServer.h>
#include <LittleFS.h>
#include <atomic>
#include <mutex>
#include <vector>

#include "appevent.hpp"
#include "log.hpp"
#include "singleton.hpp"
#include "wavfile.hpp"

/**
 * @brief Wav files of the announces: list, changes and use of each one
 * @details The files delivered with the firmware are in /wav and never change, the ones of
 *          the user are in /user. The network task only requests the changes: the main loop
 *          applies them while the repeater is idle, flash writes freeze both cores.
 */
class CAnnounces : public CSingleTon<CAnnounces>, CAppEvent
{
    friend class CSingleTon<CAnnounces>;
public:
    enum Slot { START, BEEP, END, SLOT_COUNT };

    /**
     * @brief Path of the file to play, empty if this announce is disabled
     * @details Goes back to the delivered file if the chosen one is missing
     */
    String Path (Slot pSlot);

    /**
     * @brief Declare the routes
     */
    void Register (AsyncWebServer& pServer);

    /// True if a change is requested or running
    bool IsBusy ();

    /**
     * @brief Keep the files of the user in memory, before the update of the web files erases them
     * @details Changes are refused afterwards, until Discard() or the restart
     * @return false if a change is running or without enough memory, nothing is kept then
     */
    bool Save ();

    /// The web files are not updated after all
    void Discard ();

    /**
     * @brief Write the kept files back in background, then restart
     * @param pUpdated false if the web files are damaged, they are erased then
     */
    void Restore (bool pUpdated);

protected:

    /// Apply the requested change while the repeater is idle
    void OnUpdate ();

private:
    struct Item { String name; size_t size; bool factory; };
    struct Kept { String path; uint8_t* data; size_t size; };
    struct Change
    {
        enum Type { NONE, WRITE, RENAME, REMOVE, ASSIGN } type = NONE;
        String name;
        String target;           // New name
        Slot slot = START;
        uint8_t* data = nullptr; // Owned, in PSRAM
        size_t size = 0;
    };

    CAnnounces ();
    ~CAnnounces ();

    static String PathOf (const Item& pItem);
    static void RestoreTask (void* pSelf);

    // With _mutex locked
    void Scan ();
    const Item* Find (const String& pName, bool pIgnoreCase = false) const;
    const Item* Resolve (Slot pSlot) const;
    bool Closed () const { return _kept || _uploading || _change.type != Change::NONE; }
    const char* Start ();
    const char* WriteNext ();
    const char* Assign (Slot pSlot, const String& pName);
    void Finish (const char* pError);

    /// Answers a request: 200 if pError is null
    static void Answer (AsyncWebServerRequest* pRequest, int pCode, const char* pError = nullptr);

    void SendList (AsyncWebServerRequest* pRequest);
    void SendFile (AsyncWebServerRequest* pRequest);
    void Request (AsyncWebServerRequest* pRequest, Change::Type pType);
    void UploadBegin (AsyncWebServerRequest* pRequest, size_t pTotal);
    void UploadEnd ();

    CLog* _log;
    std::mutex _mutex;
    std::vector<Item> _items;
    String _slots[SLOT_COUNT]; // Chosen names, see NO_FILE
    size_t _free;              // Space left for the files of the user
    Change _change;
    std::atomic<bool> _requested; // _change is waiting or running, read in each main loop
    bool _running;             // _change started
    const char* _error;        // Of the last change
    File _file;
    size_t _written;
    bool _uploading;
    bool _kept;
    bool _updated;
    std::vector<Kept> _files;  // Kept during the update of the web files

    // Used by the network task only
    AsyncWebServerRequest* _owner; // Upload being received
    Change _upload;
    int _code;
    const char* _uploadError;
};

#endif //ANNOUNCES_HPP
