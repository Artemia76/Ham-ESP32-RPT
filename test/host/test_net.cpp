// Copyright (c) 2026 Gianni Peschiutta (F4IKZ)
// SPDX-License-Identifier: GPL-3.0-or-later
#include <memory>
// The tests look at the main loop event
#define protected public
#include "netconfig.hpp"
#undef protected
#include "netdriver.hpp"
#include "lineeditor.hpp"
#include "Preferences.h"
#include "repeater.hpp"
#include "check.hpp"

// Copy kept by the WiFi driver
static NetSetting driver;
void NetDriver::Begin(NetSetting* s) { if (s) { s->ssid = driver.ssid; s->password = driver.password; } }
void NetDriver::Erase() { driver = NetSetting(); }

static CRepeater* repeater = CRepeater::Create();

/// Restart the MCU: everything but the NVS and the driver copy is lost
static CNetConfig* Boot() {
    CNetConfig::Kill();
    repeater->restarts = 0;
    return CNetConfig::Create();
}
static void Loop(CNetConfig* c) { c->OnUpdate(); c->OnUpdate(); }
static NetSetting Net(const char* s, const char* p, const char* h = "relais") { NetSetting n; n.ssid = s; n.password = p; n.hostname = h; return n; }

static void TestValidation() {
    CHECK(!IsValidSsid(""));
    CHECK(IsValidSsid("Ma box é"));
    CHECK(IsValidSsid(std::string(32, 'a')) && !IsValidSsid(std::string(33, 'a')));
    CHECK(!IsValidSsid("a\nb"));
    CHECK(IsValidWifiPassword("") && !IsValidWifiPassword("1234567") && IsValidWifiPassword("a b\"c\\d&"));
    CHECK(IsValidWifiPassword(std::string(63, 'a')) && !IsValidWifiPassword(std::string(64, 'a')));
    CHECK(!IsValidWifiPassword("motdepassé"));
    CHECK(IsValidHostname("F4IKZ-rpt") && IsValidHostname(std::string(31, 'a')) && !IsValidHostname(std::string(32, 'a')));
    CHECK(!IsValidHostname("") && !IsValidHostname("-a") && !IsValidHostname("a-") && !IsValidHostname("a.b") && !IsValidHostname("a b"));

    NetSetting wanted = Net("box", "");
    CHECK(PrepareNetSetting(Net("box", "password"), wanted) && wanted.password == "password");
    wanted = Net("other", "");
    CHECK(PrepareNetSetting(Net("box", "password"), wanted) && wanted.password == "");
}

static void TestLine(const char* typed, const char* command, const char* argument, const char* display, int lines = 1) {
    CLineEditor editor;
    String echo, c, a;
    int count = 0;
    for (const char* p = typed; *p; p++) {
        if (editor.Push(*p, echo)) { count++; c = editor.Command(); a = editor.Argument(); }
    }
    CHECK(count == lines && c == command && a == argument && echo == display);
}

int main() {
    const uint32_t delays[] = {1000, 2000, 4000, 8000, 16000, 30000, 30000};
    for (uint32_t i = 0; i < 7; i++) CHECK(ReconnectDelayMs(i) == delays[i]);
    CHECK(ReconnectDelayMs(1000000) == 30000);
    TestValidation();
    TestLine("show\r\n", "show", "", "show\r\n");
    TestLine("ssid Ma box \n", "ssid", "Ma box ", "ssid Ma box \r\n");
    TestLine("pass a b\r", "pass", "a b", "pass ***\r\n");
    TestLine("pasx\bs ab\x7F" "c\r", "pass", "ac", "pasx\b \bs **\b \b*\r\n");
    TestLine("host é\b\b\r", "host", "", "host é\b \b\b \b\r\n");
    TestLine("show\r\nhelp\r\n", "help", "", "show\r\nhelp\r\n", 2);
    TestLine("\b\r", "", "", "\r\n");

    // New device: portal, never closed
    CNetConfig* c = Boot();
    CHECK(c->IsPortal() && c->Current().hostname == DEFAULT_HOSTNAME);
    fakeMillis += 10 * NET_PORTAL_MS; Loop(c);
    CHECK(repeater->restarts == 0 && Preferences::nvs.empty());

    // Wrong settings refused, good ones written only once idle, then one restart
    CHECK(!c->Try(Net("box", "short")));
    repeater->idle = false;
    CHECK(c->Try(Net("box", "pass\"word"))); Loop(c);
    CHECK(Preferences::nvs.empty() && repeater->restarts == 0);
    repeater->idle = true; Loop(c); Loop(c);
    CHECK(repeater->restarts == 1);

    // Trial failed: back to the portal, with the name of the network
    c = Boot();
    CHECK(!c->IsPortal() && c->Current().ssid == "box" && c->Current().password == "pass\"word");
    fakeMillis += NET_TRIAL_MS - 1; Loop(c); CHECK(repeater->restarts == 0);
    fakeMillis += 1; Loop(c); CHECK(repeater->restarts == 1);
    c = Boot();
    CHECK(c->IsPortal() && c->FailedSsid() == "box");

    // Trial succeeded: adopted without restart
    c->Try(Net("box", "password")); Loop(c);
    c = Boot();
    CHECK(c->FailedSsid() == "");
    c->Confirm(); Loop(c);
    fakeMillis += 10 * NET_TRIAL_MS; Loop(c);
    CHECK(repeater->restarts == 0);
    c = Boot();
    CHECK(!c->IsPortal() && c->Current().ssid == "box" && c->Current().hostname == "relais");
    fakeMillis += 10 * NET_TRIAL_MS; Loop(c); // Network lost later: the settings stay
    CHECK(repeater->restarts == 0);

    // Remote change to a wrong network: the previous one comes back
    c->Try(Net("wrong", "password")); Loop(c);
    c = Boot(); CHECK(c->Current().ssid == "wrong");
    fakeMillis += NET_TRIAL_MS; Loop(c);
    c = Boot(); CHECK(c->Current().ssid == "box" && c->Current().password == "password" && c->FailedSsid() == "wrong");

    // Button: portal closed if not used
    c->OpenPortal(); CHECK(c->IsPortal());
    fakeMillis += NET_PORTAL_MS - 1; c->Touch(); Loop(c);
    fakeMillis += NET_PORTAL_MS - 1; Loop(c); CHECK(repeater->restarts == 0);
    fakeMillis += 1; Loop(c); CHECK(repeater->restarts == 1);

    // Console: saved without trial
    c = Boot(); CHECK(c->Save(Net("shack", "")));  Loop(c);
    c = Boot(); fakeMillis += 10 * NET_TRIAL_MS; Loop(c);
    CHECK(repeater->restarts == 0 && c->Current().ssid == "shack" && c->Current().password == "");

    // Previous firmware: credentials taken once
    Preferences::nvs.clear();
    driver = Net("old", "oldpassword");
    c = Boot();
    CHECK(!c->IsPortal() && c->Current().ssid == "old" && c->Current().hostname == DEFAULT_HOSTNAME);
    Loop(c); CHECK(repeater->restarts == 0 && Preferences::nvs.count("active"));
    driver = Net("older", "oldpassword");
    c = Boot(); CHECK(c->Current().ssid == "old");

    // Reset: they must not come back
    c->Reset(); Loop(c); CHECK(repeater->restarts == 1 && driver.ssid == "");
    driver = Net("old", "oldpassword");
    c = Boot(); CHECK(c->IsPortal());
    DONE();
}
