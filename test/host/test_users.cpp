// Copyright (c) 2026 Gianni Peschiutta (F4IKZ)
// SPDX-License-Identifier: GPL-3.0-or-later
// Open the internals to simulate a reboot
#include <map>
#include <mutex>
#include <vector>
#include <string>
#include <sstream>
#include <ArduinoJson.h>
#define protected public
#define private public
#include "usermanager.hpp"
#undef private
#undef protected
#include "repeater.hpp"
#include "LittleFS.h"
#include "Preferences.h"
#include "check.hpp"

int main() {
    auto reboot = [] { CUserManager::Kill(); return CUserManager::Create(); };
    auto* u = reboot();
    String token, other;
    SessionInfo info;

    // Default account: must be changed
    CHECK(u->authenticate("admin", "admin", token));
    CHECK(u->validateSession(token, info) && info.mustChangePassword && info.role == UserRole::ADMINISTRATOR);
    CHECK(!u->updateUserPassword("admin", "short"));
    CHECK(u->updateUserPassword("admin", "longenough"));
    CHECK(!u->validateSession(token, info)); // Sessions closed
    CHECK(!u->authenticate("admin", "admin", token));
    CHECK(u->authenticate("admin", "longenough", token));
    CHECK(u->validateSession(token, info) && !info.mustChangePassword);

    // No flash write while transmitting, then kept after a reboot
    CRepeater::Create()->idle = false;
    u->OnUpdate();
    CHECK(Preferences::nvs.empty());
    CRepeater::Create()->idle = true;
    u->OnUpdate();
    CHECK(Preferences::nvs.size() == 1);
    u = reboot();
    CHECK(u->authenticate("admin", "longenough", token));

    // Accounts
    CHECK(u->addUser("bob", "password1", UserRole::USER));
    CHECK(!u->addUser("bob", "password1", UserRole::USER));
    CHECK(!u->addUser("eve", "short", UserRole::USER));
    CHECK(!u->addUser("", "password1", UserRole::USER));
    CHECK(u->authenticate("bob", "password1", other) && u->validateSession(other, info) && info.username == "bob");
    CHECK(u->removeUser("bob") && !u->validateSession(other, info));
    CHECK(!u->removeUser("admin"));
    CHECK(!u->updateUserRole("admin", UserRole::USER)); // Last administrator

    // Import: refused without any change if something is wrong
    String good = u->exportConfig();
    for (const char* bad : {"", "[]", "{}", "null", "not json", "[{}]",
            "[{\"username\":\"a\",\"passwordHash\":\"x\",\"salt\":\"s\",\"role\":2}]"}) {
        CHECK(!u->importConfig(bad));
    }
    String noAdmin(good);
    noAdmin.replace(noAdmin.find("\"role\":2"), 8, "\"role\":0");
    CHECK(!u->importConfig(noAdmin));
    String badRole(good);
    badRole.replace(badRole.find("\"role\":2"), 8, "\"role\":7");
    CHECK(!u->importConfig(badRole));
    CHECK(u->validateSession(token, info));
    CHECK(u->importConfig(good));
    CHECK(!u->validateSession(token, info));
    CHECK(u->authenticate("admin", "longenough", token));

    // Sessions: limited and expired
    for (int i = 0; i < 20; i++) { fakeMillis += 10; CHECK(u->authenticate("admin", "longenough", other)); }
    CHECK(u->_sessions.size() == MAX_SESSIONS);
    CHECK(!u->validateSession(token, info) && u->validateSession(other, info));
    fakeMillis += SESSION_IDLE_MS;
    CHECK(!u->validateSession(other, info));
    CHECK(!u->validateSession("", info));

    // Too many users
    for (int i = 0; i < 30; i++) u->addUser(String("u") + String(i), "password1", UserRole::USER);
    CHECK(u->_users.size() == MAX_USERS);

    // Former storage is moved to NVS
    Preferences::nvs.clear();
    LittleFS.files["/users.json"] = good;
    u = reboot();
    CHECK(u->authenticate("admin", "longenough", token));
    u->OnUpdate();
    LittleFS.files.clear();
    u = reboot();
    CHECK(u->authenticate("admin", "longenough", token));
    DONE();
}
