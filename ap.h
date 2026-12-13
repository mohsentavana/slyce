#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include "config.h"

struct ApInfo {
    char     ssid[33];
    uint8_t  bssid[6];
    int8_t   rssi;
    uint8_t  channel;
    uint8_t  auth;
    bool     wps;
    uint8_t  rsn[RSN_MAX];
    uint8_t  rsnLen;
};

class Aps {
public:
    uint8_t count() const { return _n; }
    const ApInfo* at(uint8_t i) const { return i < _n ? &_list[i] : nullptr; }

    void    reset();
    bool    selectByIndex(uint8_t i);
    bool    selectByName(const char* ssid);
    bool    selected() const { return _sel >= 0; }
    const ApInfo& target() const { return _list[_sel]; }
    void    clearSelection() { _sel = -1; }

    void    learn(const uint8_t* frame, uint16_t len, int8_t rssi);

private:
    ApInfo  _list[MAX_APS];
    uint8_t _n = 0;
    int8_t  _sel = -1;
};

extern Aps gAps;
