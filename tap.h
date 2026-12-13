#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include "config.h"
#include "ap.h"

struct HashLine {
    uint8_t kind;        // 1 pmkid, 2 handshake
    char    text[HASH_LEN];
};

class Tap {
public:
    bool begin();
    void stop();
    void lockChannel(uint8_t ch);
    uint8_t channel() const { return _ch; }
    void hop(uint16_t ms);

    void loop();
    void flushPcap();
    uint32_t frames() const { return _frames; }
    uint32_t pcapBytes() const { return _pcapBytes; }
    bool     pcapFull() const { return _pcapBytes >= PCAP_LIMIT; }
    void     clearPcap();

    uint8_t hashCount() const { return _hashN; }
    const HashLine* hash(uint8_t i) const { return i < _hashN ? &_hash[i] : nullptr; }

    bool havePmkid() const { return _pmkidSeen; }
    bool haveHandshake() const { return _hsSeen; }
    uint32_t lastFrameAt() const { return _lastFrame; }

    void buildPmkidLine(ApInfo& ap, const uint8_t* sta, const uint8_t* pmkid);
    void buildHsLine(ApInfo& ap, const uint8_t* apMac, const uint8_t* staMac,
                     const uint8_t* anonce, const uint8_t* eapol, uint16_t eapolLen);
    void addHash(uint8_t kind, const char* line);

    volatile uint32_t m1At = 0;
    uint8_t  m1Sta[6];
    uint8_t  m1Ap[6];
    uint8_t  m1Anonce[32];
    uint8_t  m1Eapol[300];
    uint16_t m1EapolLen = 0;
    uint8_t  m1Pmkid[16];
    bool     m1HasPmkid = false;

    void onFrame(const uint8_t* f, uint16_t len, int8_t rssi);

private:
    void eapol(const uint8_t* f, uint16_t len, uint16_t off);

    HashLine _hash[MAX_HASHES];
    uint8_t  _hashN = 0;
    uint8_t  _ch = 1;
    uint32_t _frames = 0;
    uint32_t _pcapBytes = 0;
    uint32_t _lastFrame = 0;
    bool     _pmkidSeen = false;
    bool     _hsSeen = false;
};

extern Tap gTap;
