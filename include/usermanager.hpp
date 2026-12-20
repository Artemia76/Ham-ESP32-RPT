/**
 * @file usermanager.hpp
 * @author Gianni Peschiutta (F4IKZ)
 * @brief User Management for HAM-ESP32-RPT
 * @version 0.1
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

#ifndef USERMANAGER_HPP
#define USERMANAGER_HPP

#include <Arduino.h>
#include <ArduinoJson.h>
#include <vector>
#include <map>
#include <mutex>
#include "singleton.hpp"
#include "log.hpp"
#include "appevent.hpp"

constexpr size_t MAX_USERS = 16;
constexpr size_t MAX_SESSIONS = 8;
constexpr size_t MIN_PASSWORD_LENGTH = 8;
constexpr uint32_t SESSION_IDLE_MS = 12UL * 3600UL * 1000UL;

enum class UserRole {
    USER = 0,
    MODERATOR = 1,
    ADMINISTRATOR = 2
};

struct User {
    String username;
    String passwordHash;
    String salt;
    UserRole role;
    bool defaultPassword = false; // Not stored, computed when the password is known
};

/**
 * @brief Identity behind a valid session
 */
struct SessionInfo {
    String username;
    UserRole role;
    bool mustChangePassword;
};

/**
 * @brief User accounts and sessions
 * @details Accounts are kept in NVS, so that they survive an update of the web files.
 *          Called from the network task, the main loop writes the changes in flash
 *          while the repeater is idle.
 */
class CUserManager : public CSingleTon<CUserManager>, CAppEvent {
    friend class CSingleTon<CUserManager>;

public:
    bool authenticate(const String& username, const String& password, String& sessionToken);
    bool validateSession(const String& sessionToken, SessionInfo& info);
    void logout(const String& sessionToken);

    // User management (Admin only)
    bool addUser(const String& username, const String& password, UserRole role);
    bool removeUser(const String& username);
    bool updateUserRole(const String& username, UserRole role);
    bool updateUserPassword(const String& username, const String& newPassword);
    bool checkPassword(const String& username, const String& password);
    
    String getUsersJson();
    bool importConfig(const String& jsonContent);
    String exportConfig();

    String roleToString(UserRole role);
    UserRole stringToRole(const String& roleStr);

protected:
    /// Write pending changes while the repeater is idle
    void OnUpdate();

private:
    struct Session {
        String username;
        uint32_t lastSeen;
    };

    CUserManager();
    ~CUserManager();

    void loadUsers();
    bool parseUsers(const String& json, std::vector<User>& users);
    String serializeUsers();
    User* findUser(const String& username);
    int countAdmins();
    void closeSessions(const String& username);
    bool matches(const User& user, const String& password);
    String hashPassword(const String& password, const String& salt);
    String generateRandomString(int length);

    std::vector<User> _users;
    std::map<String, Session> _sessions; // Key is the token
    std::recursive_mutex _mutex;
    bool _dirty;
    CLog* _log;
    const char* _usersFile = "/users.json"; // Former storage, read once
};

#endif // USERMANAGER_HPP
