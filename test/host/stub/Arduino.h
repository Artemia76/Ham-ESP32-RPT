// Copyright (c) 2026 Gianni Peschiutta (F4IKZ)
// SPDX-License-Identifier: GPL-3.0-or-later
// Minimal Arduino environment to run the project sources on a PC
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <algorithm>
#include <string>

class String : public std::string {
    using const_iterator = void; // Hidden: ArduinoJson must see an Arduino String
public:
    String(const char* s = "") : std::string(s ? s : "") {}
    String(const std::string& s) : std::string(s) {}
    explicit String(size_t v) : std::string(std::to_string(v)) {}
    explicit String(int v) : std::string(std::to_string(v)) {}
    bool isEmpty() const { return empty(); }
    int indexOf(char c) const { size_t i = find(c); return i == npos ? -1 : (int)i; }
    String substring(size_t from, size_t to = npos) const { return substr(from, to == npos ? npos : to - from); }
    bool concat(const char* s) { append(s); return true; }
    bool concat(const char* s, unsigned n) { append(s, n); return true; }
    bool concat(char c) { push_back(c); return true; }
};
inline String operator+(const String& a, const String& b) { String r(a); r.append(b); return r; }
inline String operator+(const char* a, const String& b) { return String(a) + b; }
inline String operator+(const String& a, const char* b) { return a + String(b); }

extern uint32_t fakeMillis;
inline uint32_t millis() { return fakeMillis; }
inline long random(long n) { return rand() % n; }
