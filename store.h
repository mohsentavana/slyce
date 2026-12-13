#pragma once
#include <Arduino.h>
#include "config.h"

struct LogLine { uint32_t at; char text[100]; };

// Tiny event log plus the counters the display and the web page read.
class Store {
public:
    void logf(const char* fmt, ...);
    const char* last() const;
    uint8_t count() const { return _n; }
    const LogLine* at(uint8_t i) const { return &_log[i]; }
    void clear() { _n = 0; _head = 0; }

private:
    LogLine _log[16];
    uint8_t _n = 0, _head = 0;
};

extern Store gStore;
