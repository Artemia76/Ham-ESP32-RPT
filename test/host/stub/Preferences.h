#pragma once
#include "Arduino.h"
#include <map>
struct Preferences {
    static std::map<std::string, std::string> nvs;
    bool begin(const char*, bool) { return true; }
    void end() {}
    size_t getBytesLength(const char* k) { return nvs.count(k) ? nvs[k].size() : 0; }
    size_t getBytes(const char* k, void* b, size_t n) { memcpy(b, nvs[k].data(), std::min(n, nvs[k].size())); return n; }
    size_t putBytes(const char* k, const void* b, size_t n) { nvs[k].assign((const char*)b, n); return n; }
};
