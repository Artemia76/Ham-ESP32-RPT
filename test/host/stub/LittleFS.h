// Copyright (c) 2026 Gianni Peschiutta (F4IKZ)
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "Arduino.h"
#include <map>
struct File { String data; bool ok; explicit operator bool() const { return ok; } String readString() { return data; } void close() {} };
struct FakeFS {
    std::map<std::string, String> files;
    bool exists(const char* p) { return files.count(p); }
    File open(const char* p, const char*) { return exists(p) ? File{files[p], true} : File{"", false}; }
};
extern FakeFS LittleFS;
