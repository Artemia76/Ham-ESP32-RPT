/**
 * @file announces.cpp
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

#include <ArduinoJson.h>
#include <Preferences.h>
#include <algorithm>
#include <esp_heap_caps.h>
#include <esp_task_wdt.h>

#include "announces.hpp"
#include "audio.hpp"
#include "repeater.hpp"
#include "webserver.hpp"

using Lock = std::lock_guard<std::mutex>;

constexpr char FACTORY_DIR[] = "/wav";
constexpr char USER_DIR[] = "/user";
constexpr char TEMPORARY[] = "/user/.tmp";
constexpr char EXTENSION[] = ".wav";
constexpr char NO_FILE[] = "-"; // Not a valid name

constexpr size_t WRITE_BLOCK = 4096;    // For each main loop
constexpr size_t SPACE_MARGIN = 65536;  // Never used, the file system needs some free blocks

struct SlotInfo { const char* key; const char* factory; };
constexpr SlotInfo SLOTS[CAnnounces::SLOT_COUNT] = {{"start", "welcome"}, {"beep", "beep"}, {"end", "end"}};

/*****************************************************************************/

CAnnounces::CAnnounces () :
    _free(0),
    _requested(false),
    _running(false),
    _error(nullptr),
    _written(0),
    _uploading(false),
    _kept(false),
    _updated(false),
    _owner(nullptr),
    _code(0),
    _uploadError(nullptr)
{
    _log = CLog::Create();
    Preferences storage;
    bool saved = storage.begin("announces", true);
    for (int i = 0; i < SLOT_COUNT; i++)
    {
        _slots[i] = SLOTS[i].factory;
        // Missing until the first change: do not let the library log an error
        if (saved && storage.isKey(SLOTS[i].key)) _slots[i] = storage.getString(SLOTS[i].key, SLOTS[i].factory);
    }
    storage.end();

    if (LittleFS.exists(TEMPORARY)) LittleFS.remove(TEMPORARY);
    Scan();
}

/*****************************************************************************/

CAnnounces::~CAnnounces ()
{
}

/*****************************************************************************/

String CAnnounces::PathOf (const Item& pItem)
{
    return String(pItem.factory ? FACTORY_DIR : USER_DIR) + "/" + pItem.name + EXTENSION;
}

/*****************************************************************************/

void CAnnounces::Scan ()
{
    _items.clear();
    for (const char* folder : {FACTORY_DIR, USER_DIR})
    {
        if (!LittleFS.exists(folder)) continue;
        File dir = LittleFS.open(folder);
        for (File file = dir.openNextFile(); file; file = dir.openNextFile())
        {
            String name = file.name();
            if (file.isDirectory() || !name.endsWith(EXTENSION)) continue;
            name.remove(name.length() - strlen(EXTENSION));
            if (IsValidAnnounceName(name.c_str())) _items.push_back({name, file.size(), folder == FACTORY_DIR});
        }
    }
    std::sort(_items.begin(), _items.end(), [](const Item& a, const Item& b)
    {
        if (a.factory != b.factory) return a.factory;
        return strcasecmp(a.name.c_str(), b.name.c_str()) < 0;
    });
    size_t used = LittleFS.usedBytes() + SPACE_MARGIN;
    size_t total = LittleFS.totalBytes();
    _free = total > used ? total - used : 0;
}

/*****************************************************************************/

const CAnnounces::Item* CAnnounces::Find (const String& pName, bool pIgnoreCase) const
{
    for (const Item& item : _items)
    {
        if (pIgnoreCase ? item.name.equalsIgnoreCase(pName) : item.name == pName) return &item;
    }
    return nullptr;
}

/*****************************************************************************/

const CAnnounces::Item* CAnnounces::Resolve (Slot pSlot) const
{
    if (_slots[pSlot] == NO_FILE) return nullptr;
    const Item* item = Find(_slots[pSlot]);
    return item != nullptr ? item : Find(SLOTS[pSlot].factory);
}

/*****************************************************************************/

String CAnnounces::Path (Slot pSlot)
{
    Lock lock(_mutex);
    const Item* item = Resolve(pSlot);
    return item != nullptr ? PathOf(*item) : String();
}

/*****************************************************************************/

bool CAnnounces::IsBusy ()
{
    Lock lock(_mutex);
    return Closed();
}

/*****************************************************************************/

void CAnnounces::OnUpdate ()
{
    if (!_requested) return; // The audio runs in the same loop: do not wait for the web server
    Lock lock(_mutex);
    if (_change.type == Change::NONE || _kept) return;

    if (!_running)
    {
        // Wait for the end of the transmission. A file being played cannot be removed.
        CRepeater* repeater = CRepeater::Create();
        if (!repeater->IsIdle() || CAudio::Create()->IsFileOpen() || !repeater->EnterMaintenance()) return;
        _running = true;
        const char* error = Start();
        if (error != nullptr || _change.type != Change::WRITE) Finish(error);
        return;
    }

    const char* error = WriteNext();
    if (error != nullptr || _written == _change.size) Finish(error);
}

/*****************************************************************************/

const char* CAnnounces::Start ()
{
    // Checked by the request, but the list may have changed since
    const Item* item = Find(_change.name);
    switch (_change.type)
    {
        case Change::WRITE:
            if (!LittleFS.exists(USER_DIR) && !LittleFS.mkdir(USER_DIR)) return "write";
            _file = LittleFS.open(TEMPORARY, "w");
            _written = 0;
            return _file ? nullptr : "write";

        case Change::RENAME:
        {
            if (item == nullptr || item->factory) return "missing";
            Item renamed = {_change.target, 0, false};
            if (!LittleFS.rename(PathOf(*item), PathOf(renamed))) return "write";
            const char* error = nullptr;
            for (int i = 0; i < SLOT_COUNT; i++)
            {
                if (_slots[i] != _change.name) continue;
                const char* result = Assign((Slot)i, _change.target);
                if (result != nullptr) error = result;
            }
            return error;
        }

        case Change::REMOVE:
            if (item == nullptr || item->factory) return "missing";
            return LittleFS.remove(PathOf(*item)) ? nullptr : "write";

        case Change::ASSIGN:
            return Assign(_change.slot, _change.name);

        default:
            return nullptr;
    }
}

/*****************************************************************************/

const char* CAnnounces::WriteNext ()
{
    size_t length = std::min(WRITE_BLOCK, _change.size - _written);
    if (_file.write(_change.data + _written, length) != length) return "write";
    _written += length;
    if (_written < _change.size) return nullptr;

    // The last data may only be written, or refused, when closing: check the result
    _file.close();
    File written = LittleFS.open(TEMPORARY, "r");
    bool complete = written && written.size() == _change.size;
    written.close();
    Item item = {_change.name, _change.size, false};
    return complete && LittleFS.rename(TEMPORARY, PathOf(item)) ? nullptr : "write";
}

/*****************************************************************************/

const char* CAnnounces::Assign (Slot pSlot, const String& pName)
{
    Preferences storage;
    bool ok = storage.begin("announces", false) &&
        storage.putString(SLOTS[pSlot].key, pName) == pName.length();
    storage.end();
    if (!ok) return "write";
    _slots[pSlot] = pName;
    return nullptr;
}

/*****************************************************************************/

void CAnnounces::Finish (const char* pError)
{
    if (_file) _file.close();
    if (pError != nullptr)
    {
        _log->Message("Announces: change failed", CLog::ERROR);
        if (_change.type == Change::WRITE && LittleFS.exists(TEMPORARY)) LittleFS.remove(TEMPORARY);
    }
    heap_caps_free(_change.data);
    if (_change.type != Change::ASSIGN) Scan();
    _change = Change();
    _requested = false;
    _running = false;
    _error = pError;
    CRepeater::Create()->LeaveMaintenance();
}

/*****************************************************************************/

bool CAnnounces::Save ()
{
    Lock lock(_mutex);
    if (Closed()) return false;
    _kept = true;
    bool ok = true;
    for (const Item& item : _items)
    {
        if (item.factory) continue;
        uint8_t* data = (uint8_t*)heap_caps_malloc(item.size, MALLOC_CAP_SPIRAM);
        if (data == nullptr) { ok = false; break; }
        _files.push_back({PathOf(item), data, item.size});

        File file = LittleFS.open(PathOf(item), "r");
        size_t done = 0;
        while (file && done < item.size)
        {
            size_t length = file.read(data + done, std::min((size_t)16384, item.size - done));
            if (length == 0) break;
            done += length;
            // Some seconds if there are many files
            if (esp_task_wdt_status(nullptr) == ESP_OK) esp_task_wdt_reset();
        }
        if (done != item.size) { ok = false; break; }
    }
    if (ok) return true;

    for (Kept& kept : _files) heap_caps_free(kept.data);
    _files.clear();
    _kept = false;
    return false;
}

/*****************************************************************************/

void CAnnounces::Discard ()
{
    Lock lock(_mutex);
    for (Kept& kept : _files) heap_caps_free(kept.data);
    _files.clear();
    _kept = false;
}

/*****************************************************************************/

void CAnnounces::Restore (bool pUpdated)
{
    _updated = pUpdated;
    // Not in the network task nor in the main loop: longer than their watchdog
    if (_files.empty() || xTaskCreate(RestoreTask, "announces", 8192, this, 1, nullptr) != pdPASS)
    {
        CRepeater::Create()->RequestRestart();
    }
}

/*****************************************************************************/

void CAnnounces::RestoreTask (void* pSelf)
{
    CAnnounces* self = (CAnnounces*)pSelf;
    // What is left of an interrupted update is not a usable file system
    bool ok = (self->_updated || LittleFS.format()) && LittleFS.begin();
    if (ok && !LittleFS.exists(USER_DIR)) ok = LittleFS.mkdir(USER_DIR);
    for (const Kept& kept : self->_files)
    {
        if (!ok) break;
        // The new web files may be larger: the announces which do not fit are lost
        size_t used = LittleFS.usedBytes() + SPACE_MARGIN;
        bool written = used + kept.size <= LittleFS.totalBytes();
        if (written)
        {
            File file = LittleFS.open(TEMPORARY, "w");
            written = file && file.write(kept.data, kept.size) == kept.size;
            file.close();
            written = written && LittleFS.rename(TEMPORARY, kept.path);
        }
        if (!written) self->_log->Message("Announce lost: " + kept.path, CLog::ERROR);
    }
    self->_log->Message(ok ? "Announces written back" : "Announces lost", ok ? CLog::NORMAL : CLog::ERROR);
    LittleFS.end();
    CRepeater::Create()->RequestRestart();
    vTaskDelete(nullptr);
}

/*****************************************************************************/

void CAnnounces::Register (AsyncWebServer& pServer)
{
    pServer.on("/announces/file", HTTP_GET, [this](AsyncWebServerRequest* request) { SendFile(request); });
    pServer.on("/announces/rename", HTTP_POST, [this](AsyncWebServerRequest* request) { Request(request, Change::RENAME); });
    pServer.on("/announces/delete", HTTP_POST, [this](AsyncWebServerRequest* request) { Request(request, Change::REMOVE); });
    pServer.on("/announces/assign", HTTP_POST, [this](AsyncWebServerRequest* request) { Request(request, Change::ASSIGN); });

    // The body is the file, its name is in the address
    pServer.on("/announces/upload", HTTP_POST,
        [this](AsyncWebServerRequest* request)
        {
            if (!CWebServer::Require(request, UserRole::MODERATOR)) return;
            if (request == _owner) Answer(request, _code, _uploadError);
            else Answer(request, _owner != nullptr ? 409 : 400, _owner != nullptr ? "busy" : "invalid");
        },
        nullptr,
        [this](AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total)
        {
            if (index == 0) UploadBegin(request, total);
            if (request != _owner || _upload.data == nullptr || index + len > _upload.size) return;
            memcpy(_upload.data + index, data, len);
            if (index + len == total) UploadEnd();
        });

    // Last: the server also gives it what follows "/announces/"
    pServer.on("/announces", HTTP_GET, [this](AsyncWebServerRequest* request) { SendList(request); });
}

/*****************************************************************************/

void CAnnounces::Answer (AsyncWebServerRequest* pRequest, int pCode, const char* pError)
{
    CWebServer::SendStatus(pRequest, pCode, pError);
}

/*****************************************************************************/

void CAnnounces::SendList (AsyncWebServerRequest* pRequest)
{
    if (!CWebServer::Require(pRequest, UserRole::USER)) return;
    JsonDocument json;
    std::vector<Item> items;
    {
        // Only copies: the repeater needs this lock to start an announce
        Lock lock(_mutex);
        items = _items;
        for (int i = 0; i < SLOT_COUNT; i++)
        {
            const Item* item = Resolve((Slot)i);
            json["slots"][SLOTS[i].key] = item != nullptr ? item->name : String();
        }
        json["free"] = _free;
        json["busy"] = _running ? "writing" : (Closed() ? "waiting" : "");
        json["error"] = _error != nullptr ? _error : "";
    }
    JsonArray files = json["files"].to<JsonArray>();
    for (const Item& item : items)
    {
        JsonObject file = files.add<JsonObject>();
        file["name"] = item.name;
        file["size"] = item.size;
        file["factory"] = item.factory;
    }
    CWebServer::SendJson(pRequest, json);
}

/*****************************************************************************/

void CAnnounces::SendFile (AsyncWebServerRequest* pRequest)
{
    if (!CWebServer::Require(pRequest, UserRole::USER)) return;
    const AsyncWebParameter* name = pRequest->getParam("name");
    String path;
    if (name != nullptr)
    {
        // Only the files of the list, never a path from the request
        Lock lock(_mutex);
        const Item* item = Find(name->value());
        if (item != nullptr && !_kept) path = PathOf(*item);
    }
    if (path.isEmpty()) Answer(pRequest, 404, "missing");
    else pRequest->send(LittleFS, path, "audio/wav");
}

/*****************************************************************************/

void CAnnounces::Request (AsyncWebServerRequest* pRequest, Change::Type pType)
{
    if (!CWebServer::Require(pRequest, UserRole::MODERATOR)) return;
    Change change;
    change.type = pType;
    change.name = CWebServer::Param(pRequest, "name");
    change.target = CWebServer::Param(pRequest, "target");

    Lock lock(_mutex);
    if (Closed()) return Answer(pRequest, 409, "busy");
    const Item* item = Find(change.name);

    if (pType == Change::ASSIGN)
    {
        String key = CWebServer::Param(pRequest, "slot");
        int slot = 0;
        while (slot < SLOT_COUNT && key != SLOTS[slot].key) slot++;
        if (slot == SLOT_COUNT) return Answer(pRequest, 400, "invalid");
        change.slot = (Slot)slot;
        if (change.name.isEmpty()) change.name = NO_FILE;
        else if (item == nullptr) return Answer(pRequest, 404, "missing");
    }
    else
    {
        if (item == nullptr) return Answer(pRequest, 404, "missing");
        if (item->factory) return Answer(pRequest, 403, "factory");
        if (pType == Change::REMOVE)
        {
            for (const String& used : _slots) if (used == change.name) return Answer(pRequest, 409, "used");
        }
        else
        {
            if (!IsValidAnnounceName(change.target.c_str())) return Answer(pRequest, 400, "name");
            // Only the case may change
            const Item* other = Find(change.target, true);
            if (other != nullptr && other != item) return Answer(pRequest, 409, "exists");
            if (change.target == change.name) return Answer(pRequest, 200);
        }
    }
    _change = change;
    _requested = true;
    _error = nullptr;
    Answer(pRequest, 200);
}

/*****************************************************************************/

void CAnnounces::UploadBegin (AsyncWebServerRequest* pRequest, size_t pTotal)
{
    // Refused requests are answered once the body is received
    const char* error;
    if (CWebServer::CheckAccess(pRequest, UserRole::MODERATOR, error) != 200) return;
    if (_owner != nullptr) return;

    const AsyncWebParameter* name = pRequest->getParam("name");
    _owner = pRequest;
    _upload = Change();
    auto refuse = [this](int code, const char* error) { _code = code; _uploadError = error; };
    refuse(400, "invalid");
    pRequest->onDisconnect([this, pRequest]()
    {
        if (_owner != pRequest) return;
        if (_upload.data != nullptr)
        {
            // Connection lost before the end
            heap_caps_free(_upload.data);
            _upload = Change();
            Lock lock(_mutex);
            _uploading = false;
        }
        _owner = nullptr;
    });

    if (name == nullptr || !IsValidAnnounceName(name->value().c_str())) return refuse(400, "name");
    if (pTotal <= WAV_HEADER || pTotal > WAV_MAX_SIZE) return refuse(413, "size");

    Lock lock(_mutex);
    if (Closed()) return refuse(409, "busy");
    if (Find(name->value(), true) != nullptr) return refuse(409, "exists");
    if (pTotal > _free) return refuse(507, "full");
    _upload.data = (uint8_t*)heap_caps_malloc(pTotal, MALLOC_CAP_SPIRAM);
    if (_upload.data == nullptr) return refuse(500, "memory");
    _upload.type = Change::WRITE;
    _upload.name = name->value();
    _upload.size = pTotal;
    _uploading = true;
}

/*****************************************************************************/

void CAnnounces::UploadEnd ()
{
    Lock lock(_mutex);
    _uploading = false;
    if (IsValidWav(_upload.data, _upload.size))
    {
        _change = _upload; // The main loop frees the data
        _requested = true;
        _error = nullptr;
        _code = 200;
    }
    else heap_caps_free(_upload.data);
    _upload = Change();
}
