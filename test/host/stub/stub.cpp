// Copyright (c) 2026 Gianni Peschiutta (F4IKZ)
// SPDX-License-Identifier: GPL-3.0-or-later
#include "Arduino.h"
#include "LittleFS.h"
#include "Preferences.h"
#include "log.hpp"
#include "appevent.hpp"
uint32_t fakeMillis = 1000;
FakeFS LittleFS;
std::map<std::string, std::string> Preferences::nvs;
CLog::CLog() {}
CLog::~CLog() {}
void CLog::Message(const String&, bool, Level) {}
void CLog::Message(const String&, Level) {}
CAppEvent::CAppEvent() {}
CAppEvent::~CAppEvent() {}
