/**
 * @file usermanager.cpp
 * @author Gianni Peschiutta (F4IKZ)
 * @brief Implementation of User Management
 * @date 2026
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

#include "usermanager.hpp"
#include "repeater.hpp"
#include <LittleFS.h>
#include <Preferences.h>
#include <psa/crypto.h>

typedef std::lock_guard<std::recursive_mutex> Lock;

CUserManager::CUserManager() : _dirty(false) {
    _log = CLog::Create();
    loadUsers();
}

CUserManager::~CUserManager() {}

void CUserManager::loadUsers() {
    Preferences storage;
    if (storage.begin("users", true)) {
        size_t size = storage.getBytesLength("accounts");
        std::vector<char> buffer(size + 1, 0);
        if (size > 0) storage.getBytes("accounts", buffer.data(), size);
        storage.end();
        if (size > 0 && parseUsers(buffer.data(), _users)) {
            _log->Message("Loaded " + String(_users.size()) + " users.");
            return;
        }
    }

    // Accounts were stored with the web files before
    if (LittleFS.exists(_usersFile)) {
        File file = LittleFS.open(_usersFile, "r");
        String json = file ? file.readString() : String();
        file.close();
        if (parseUsers(json, _users)) {
            _log->Message("Moved " + String(_users.size()) + " users to NVS.");
            _dirty = true;
            return;
        }
    }

    _log->Message("No valid account found, creating default admin account.");
    User admin;
    admin.username = "admin";
    admin.salt = generateRandomString(16);
    admin.passwordHash = hashPassword("admin", admin.salt);
    admin.role = UserRole::ADMINISTRATOR;
    admin.defaultPassword = true;
    _users.assign(1, admin);
    _dirty = true;
}

void CUserManager::OnUpdate() {
    // Flash writes freeze both cores: never while transmitting
    if (!_dirty || !CRepeater::Create()->IsIdle()) return;

    Lock lock(_mutex);
    String json = serializeUsers();
    Preferences storage;
    bool ok = storage.begin("users", false) &&
              storage.putBytes("accounts", json.c_str(), json.length()) == json.length();
    storage.end();
    if (!ok) _log->Message("Failed to save users.", CLog::ERROR);
    _dirty = false;
}

/// Read and check accounts, users is only changed if everything is valid
bool CUserManager::parseUsers(const String& json, std::vector<User>& users) {
    JsonDocument doc;
    if (deserializeJson(doc, json)) return false;
    if (!doc.is<JsonArray>()) return false;

    std::vector<User> result;
    bool hasAdmin = false;
    for (JsonVariant item : doc.as<JsonArray>()) {
        if (!item["username"].is<const char*>() || !item["passwordHash"].is<const char*>() ||
            !item["salt"].is<const char*>() || !item["role"].is<int>()) return false;

        User user;
        user.username = item["username"].as<const char*>();
        user.passwordHash = item["passwordHash"].as<const char*>();
        user.salt = item["salt"].as<const char*>();
        int role = item["role"].as<int>();
        if (user.username.length() < 1 || user.username.length() > 32 ||
            user.passwordHash.length() != 64 ||
            user.salt.length() < 1 || user.salt.length() > 32 ||
            role < (int)UserRole::USER || role > (int)UserRole::ADMINISTRATOR) return false;
        for (const auto& other : result) {
            if (other.username == user.username) return false;
        }
        user.role = (UserRole)role;
        user.defaultPassword = user.username == "admin" && matches(user, "admin");
        hasAdmin = hasAdmin || user.role == UserRole::ADMINISTRATOR;
        result.push_back(user);
        if (result.size() > MAX_USERS) return false;
    }
    if (!hasAdmin) return false;
    users.swap(result);
    return true;
}

String CUserManager::serializeUsers() {
    JsonDocument doc;
    JsonArray array = doc.to<JsonArray>();
    for (const auto& user : _users) {
        JsonObject obj = array.add<JsonObject>();
        obj["username"] = user.username;
        obj["passwordHash"] = user.passwordHash;
        obj["salt"] = user.salt;
        obj["role"] = (int)user.role;
    }
    String output;
    serializeJson(doc, output);
    return output;
}

User* CUserManager::findUser(const String& username) {
    for (auto& user : _users) {
        if (user.username == username) return &user;
    }
    return nullptr;
}

int CUserManager::countAdmins() {
    int count = 0;
    for (const auto& user : _users) {
        if (user.role == UserRole::ADMINISTRATOR) count++;
    }
    return count;
}

void CUserManager::closeSessions(const String& username) {
    for (auto it = _sessions.begin(); it != _sessions.end();) {
        if (it->second.username == username) it = _sessions.erase(it);
        else ++it;
    }
}

String CUserManager::hashPassword(const String& password, const String& salt) {
    String input = password + salt;
    unsigned char hash[32];
    size_t hashLength = 0;
    if (psa_crypto_init() != PSA_SUCCESS ||
        psa_hash_compute(PSA_ALG_SHA_256, (const uint8_t*)input.c_str(), input.length(),
                         hash, sizeof(hash), &hashLength) != PSA_SUCCESS) {
        _log->Message("Failed to compute password hash.");
        return ""; // Never accepted by matches()
    }

    String hexHash = "";
    for (int i = 0; i < 32; i++) {
        char buf[3];
        sprintf(buf, "%02x", hash[i]);
        hexHash += buf;
    }
    return hexHash;
}

String CUserManager::generateRandomString(int length) {
    const char charset[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    String result = "";
    for (int i = 0; i < length; i++) {
        result += charset[random(sizeof(charset) - 1)];
    }
    return result;
}

bool CUserManager::matches(const User& user, const String& password) {
    String hash = hashPassword(password, user.salt);
    return !hash.isEmpty() && hash == user.passwordHash;
}

bool CUserManager::checkPassword(const String& username, const String& password) {
    Lock lock(_mutex);
    User* user = findUser(username);
    return user != nullptr && matches(*user, password);
}

bool CUserManager::authenticate(const String& username, const String& password, String& sessionToken) {
    Lock lock(_mutex);
    if (!checkPassword(username, password)) {
        _log->Message("Authentication failed for user: " + username);
        return false;
    }

    // Forget expired sessions, then the oldest one if there are still too many
    uint32_t now = millis();
    for (auto it = _sessions.begin(); it != _sessions.end();) {
        if (now - it->second.lastSeen >= SESSION_IDLE_MS) it = _sessions.erase(it);
        else ++it;
    }
    if (_sessions.size() >= MAX_SESSIONS) {
        auto oldest = _sessions.begin();
        for (auto it = _sessions.begin(); it != _sessions.end(); ++it) {
            if (now - it->second.lastSeen > now - oldest->second.lastSeen) oldest = it;
        }
        _sessions.erase(oldest);
    }

    sessionToken = generateRandomString(32);
    _sessions[sessionToken] = {username, now};
    _log->Message("User " + username + " authenticated.");
    return true;
}

bool CUserManager::validateSession(const String& sessionToken, SessionInfo& info) {
    Lock lock(_mutex);
    auto it = _sessions.find(sessionToken);
    if (it == _sessions.end()) return false;
    User* user = findUser(it->second.username);
    if (user == nullptr || millis() - it->second.lastSeen >= SESSION_IDLE_MS) {
        _sessions.erase(it);
        return false;
    }
    it->second.lastSeen = millis();
    info = {user->username, user->role, user->defaultPassword};
    return true;
}

void CUserManager::logout(const String& sessionToken) {
    Lock lock(_mutex);
    _sessions.erase(sessionToken);
}

bool CUserManager::addUser(const String& username, const String& password, UserRole role) {
    Lock lock(_mutex);
    if (username.length() < 1 || username.length() > 32) return false;
    if (password.length() < MIN_PASSWORD_LENGTH) return false;
    if (_users.size() >= MAX_USERS || findUser(username) != nullptr) return false;

    User user;
    user.username = username;
    user.salt = generateRandomString(16);
    user.passwordHash = hashPassword(password, user.salt);
    user.role = role;
    if (user.passwordHash.isEmpty()) return false;
    _users.push_back(user);
    _dirty = true;
    return true;
}

bool CUserManager::removeUser(const String& username) {
    Lock lock(_mutex);
    if (username == "admin") return false; // Prevent removing default admin
    for (auto it = _users.begin(); it != _users.end(); ++it) {
        if (it->username == username) {
            if (it->role == UserRole::ADMINISTRATOR && countAdmins() <= 1) return false;
            closeSessions(username);
            _users.erase(it);
            _dirty = true;
            return true;
        }
    }
    return false;
}

bool CUserManager::updateUserRole(const String& username, UserRole role) {
    Lock lock(_mutex);
    User* user = findUser(username);
    if (user == nullptr) return false;
    if (user->role == UserRole::ADMINISTRATOR && role != UserRole::ADMINISTRATOR && countAdmins() <= 1) return false;
    user->role = role;
    closeSessions(username);
    _dirty = true;
    return true;
}

bool CUserManager::updateUserPassword(const String& username, const String& newPassword) {
    Lock lock(_mutex);
    User* user = findUser(username);
    if (user == nullptr || newPassword.length() < MIN_PASSWORD_LENGTH) return false;
    String salt = generateRandomString(16);
    String hash = hashPassword(newPassword, salt);
    if (hash.isEmpty()) return false;
    user->salt = salt;
    user->passwordHash = hash;
    user->defaultPassword = false;
    closeSessions(username);
    _dirty = true;
    return true;
}

String CUserManager::getUsersJson() {
    Lock lock(_mutex);
    JsonDocument doc;
    JsonArray array = doc.to<JsonArray>();
    for (const auto& user : _users) {
        JsonObject obj = array.add<JsonObject>();
        obj["username"] = user.username;
        obj["role"] = roleToString(user.role);
    }
    String output;
    serializeJson(doc, output);
    return output;
}

bool CUserManager::importConfig(const String& jsonContent) {
    Lock lock(_mutex);
    if (!parseUsers(jsonContent, _users)) return false;
    _sessions.clear(); // Accounts may have changed: everybody logs in again
    _dirty = true;
    return true;
}

String CUserManager::exportConfig() {
    Lock lock(_mutex);
    return serializeUsers();
}

String CUserManager::roleToString(UserRole role) {
    switch (role) {
        case UserRole::ADMINISTRATOR: return "Administrateur";
        case UserRole::MODERATOR: return "Modérateur";
        case UserRole::USER: return "Utilisateur";
        default: return "Inconnu";
    }
}

UserRole CUserManager::stringToRole(const String& roleStr) {
    if (roleStr == "Administrateur") return UserRole::ADMINISTRATOR;
    if (roleStr == "Modérateur") return UserRole::MODERATOR;
    return UserRole::USER;
}
