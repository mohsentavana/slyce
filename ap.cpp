#include "ap.h"

Aps gAps;

static void ieWalk(const uint8_t* p, uint16_t len,
                   void (*cb)(uint8_t id, const uint8_t* d, uint8_t l, void* ctx), void* ctx) {
    uint16_t i = 0;
    while (i + 2 <= len) {
        uint8_t id = p[i];
        uint8_t l = p[i + 1];
        if (i + 2 + l > len) break;
        cb(id, p + i + 2, l, ctx);
        i += 2 + l;
    }
}

static void learnIe(uint8_t id, const uint8_t* d, uint8_t l, void* vctx) {
    ApInfo* ap = (ApInfo*)vctx;
    if (id == 0 && l <= 32) {
        memcpy(ap->ssid, d, l);
        ap->ssid[l] = 0;
    } else if (id == 3 && l >= 1) {
        ap->channel = d[0];
    } else if (id == 48 && l <= RSN_MAX) {
        memcpy(ap->rsn, d, l);
        ap->rsnLen = l;
        ap->auth = 3;
    } else if (id == 221 && l >= 4) {
        if (d[0] == 0x00 && d[1] == 0x50 && d[2] == 0xF2 && d[3] == 0x04) ap->wps = true;
    }
}

void Aps::learn(const uint8_t* f, uint16_t len, int8_t rssi) {
    if (len < 36) return;
    uint8_t sub = (f[0] >> 4) & 0x0F;
    if (sub != 8 && sub != 5) return;

    const uint8_t* bssid = f + 16;
    int idx = -1;
    for (uint8_t i = 0; i < _n; i++)
        if (!memcmp(_list[i].bssid, bssid, 6)) { idx = i; break; }

    if (idx < 0) {
        if (_n >= MAX_APS) return;
        idx = _n++;
        memset(&_list[idx], 0, sizeof(ApInfo));
        memcpy(_list[idx].bssid, bssid, 6);
    }

    ApInfo& ap = _list[idx];
    ap.ssid[0] = 0;
    ap.wps = false;
    ap.rsnLen = 0;
    ap.auth = 0;
    ap.rssi = rssi;
    ap.channel = 0;

    ieWalk(f + 36, len - 36, learnIe, &ap);
    if (!ap.channel) ap.channel = 6;
}

void Aps::reset() {
    _n = 0;
    _sel = -1;
}

bool Aps::selectByIndex(uint8_t i) {
    if (i >= _n) return false;
    _sel = (int8_t)i;
    return true;
}

bool Aps::selectByName(const char* ssid) {
    for (uint8_t i = 0; i < _n; i++) {
        if (!strcmp(_list[i].ssid, ssid)) { _sel = (int8_t)i; return true; }
    }
    return false;
}
