#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include "config.h"
#include "ap.h"

// Frames we put on air ourselves: an open auth + association as a phantom
// client (this is what makes the AP hand out an M1 with the PMKID), and the
// deauth burst that forces real clients to re-handshake.
class Attack {
public:
    void   begin();
    void   randomMac();
    bool   assoc(const ApInfo& ap);
    bool   auth(const ApInfo& ap);
    void   deauth(const uint8_t* bssid, uint16_t count, uint16_t gapMs);
    const uint8_t* mac() const { return _mac; }

private:
    uint8_t _mac[6] = { 0x02, 0, 0, 0, 0, 1 };
};

extern Attack gAtk;
