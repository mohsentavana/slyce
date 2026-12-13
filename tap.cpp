#include "tap.h"
#include <LittleFS.h>
#include <esp_wifi.h>

Tap gTap;

struct Slot {
    uint16_t len;
    uint8_t  data[FRAME_MAX];
};

static Slot          s_ring[RING_SLOTS];
static volatile uint8_t s_head = 0;
static volatile uint8_t s_tail = 0;
static File          s_pcap;
static bool          s_pcapOpen = false;

static void pcapHeader(File& f) {
    uint8_t h[24];
    uint32_t magic = 0xa1b2c3d4, ver = 0x00040002, snaplen = 65535, net = 127;
    memcpy(h + 0, &magic, 4);
    memcpy(h + 4, &ver, 4);
    memset(h + 8, 0, 8);
    memcpy(h + 16, &snaplen, 4);
    memcpy(h + 20, &net, 4);
    f.write(h, 24);
}

static void ringPush(const uint8_t* data, uint16_t len) {
    uint8_t next = (s_head + 1) % RING_SLOTS;
    if (next == s_tail) return;
    Slot& s = s_ring[s_head];
    if (len > FRAME_MAX) len = FRAME_MAX;
    memcpy(s.data, data, len);
    s.len = len;
    s_head = next;
}

static void promiscCb(void* buf, wifi_promiscuous_pkt_type_t type) {
    wifi_promiscuous_pkt_t* pkt = (wifi_promiscuous_pkt_t*)buf;
    uint16_t len = pkt->rx_ctrl.sig_len;
    if (len < 24 || len > FRAME_MAX) return;

    const uint8_t* f = pkt->payload;
    uint8_t fc = f[0];
    uint8_t ftype = (fc >> 2) & 3;
    uint8_t sub = (fc >> 4) & 0x0F;

    if (ftype == 0 && (sub == 8 || sub == 5)) {
        gAps.learn(f, len, pkt->rx_ctrl.rssi);
        return;
    }
    if (ftype != 2) return;

    for (uint16_t i = 24; i + 8 < len && i < 90; i++) {
        if (f[i] == 0x88 && f[i + 1] == 0x8E) {
            ringPush(f, len);
            gTap.onFrame(f, len, pkt->rx_ctrl.rssi);
            break;
        }
    }
}

static void hexTo(char* dst, const uint8_t* src, uint16_t n) {
    static const char* h = "0123456789abcdef";
    for (uint16_t i = 0; i < n; i++) {
        dst[2 * i] = h[src[i] >> 4];
        dst[2 * i + 1] = h[src[i] & 15];
    }
    dst[2 * n] = 0;
}

void Tap::addHash(uint8_t kind, const char* line) {
    for (uint8_t i = 0; i < _hashN; i++)
        if (!strcmp(_hash[i].text, line)) return;
    if (_hashN >= MAX_HASHES) {
        memmove(&_hash[0], &_hash[1], sizeof(HashLine) * (MAX_HASHES - 1));
        _hashN = MAX_HASHES - 1;
    }
    _hash[_hashN].kind = kind;
    snprintf(_hash[_hashN].text, HASH_LEN, "%s", line);
    _hashN++;

    File f = LittleFS.open("/hashes.txt", "a");
    if (f) { f.printf("%s\n", line); f.close(); }
    Serial.printf("[hash] %s\n", line);
}

void Tap::buildPmkidLine(ApInfo& ap, const uint8_t* sta, const uint8_t* pmkid) {
    char line[HASH_LEN];
    char apHex[13], stHex[13], ess[72], pk[33];
    hexTo(apHex, ap.bssid, 6);
    hexTo(stHex, sta, 6);
    hexTo(ess, (const uint8_t*)ap.ssid, strlen(ap.ssid));
    hexTo(pk, pmkid, 16);
    snprintf(line, sizeof(line), "WPA*01*%s*%s*%s*%s***", pk, apHex, stHex, ess);
    addHash(1, line);
    _pmkidSeen = true;
}

void Tap::buildHsLine(ApInfo& ap, const uint8_t* apMac, const uint8_t* staMac,
                      const uint8_t* anonce, const uint8_t* eapol, uint16_t eapolLen) {
    if (eapolLen < 99 || eapolLen > 256) return;

    uint8_t copy[300];
    memcpy(copy, eapol, eapolLen);
    memset(copy + 81, 0, 16);

    char eapHex[520], micHex[33], anHex[65], apHex[13], stHex[13], ess[72];
    hexTo(eapHex, copy, eapolLen);
    hexTo(micHex, eapol + 81, 16);
    hexTo(anHex, anonce, 32);
    hexTo(apHex, apMac, 6);
    hexTo(stHex, staMac, 6);
    hexTo(ess, (const uint8_t*)ap.ssid, strlen(ap.ssid));

    char line[600];
    snprintf(line, sizeof(line), "WPA*02*%s*%s*%s*%s*%s*%s*00",
             micHex, apHex, stHex, ess, anHex, eapHex);
    addHash(2, line);
    _hsSeen = true;
}

void Tap::eapol(const uint8_t* f, uint16_t len, uint16_t off) {
    const uint8_t* e = f + off;
    uint16_t elen = len - off;
    if (elen < 99) return;
    if (e[1] != 3) return;
    if (e[4] != 2) return;

    uint16_t ki = ((uint16_t)e[5] << 8) | e[6];
    bool ack    = ki & 0x0080;
    bool micSet = ki & 0x0100;
    bool secure = ki & 0x0200;

    const uint8_t* src = f + 10;
    const uint8_t* dst = f + 4;

    if (ack && !micSet) {
        memcpy(m1Ap, src, 6);
        memcpy(m1Sta, dst, 6);
        memcpy(m1Anonce, e + 17, 32);
        m1EapolLen = elen > 300 ? 300 : elen;
        memcpy(m1Eapol, e, m1EapolLen);
        m1HasPmkid = false;

        uint16_t kdLen = ((uint16_t)e[97] << 8) | e[98];
        if (99 + kdLen <= elen) {
            for (uint16_t i = 99; i + 22 <= 99 + kdLen; i++) {
                if (e[i] == 0xDD && e[i + 1] == 0x14 &&
                    e[i + 2] == 0x00 && e[i + 3] == 0x0F &&
                    e[i + 4] == 0xAC && e[i + 5] == 0x04) {
                    memcpy(m1Pmkid, e + i + 6, 16);
                    m1HasPmkid = true;
                    break;
                }
            }
        }
        m1At = millis();
        return;
    }

    if (!ack && micSet && !secure) {
        if (!m1EapolLen) return;
        if (memcmp(m1Sta, src, 6) != 0) return;
        if (!gAps.selected()) return;

        ApInfo ap;
        memcpy(&ap, &gAps.target(), sizeof(ApInfo));
        buildHsLine(ap, m1Ap, src, m1Anonce, e, elen);
    }
}

void Tap::onFrame(const uint8_t* f, uint16_t len, int8_t rssi) {
    _frames++;
    _lastFrame = millis();
    (void)rssi;
    if (((f[0] >> 2) & 3) != 2) return;

    for (uint16_t i = 24; i + 8 < len && i < 90; i++) {
        if (f[i] == 0x88 && f[i + 1] == 0x8E) {
            eapol(f, len, i - 6);
            break;
        }
    }
}

void Tap::flushPcap() {
    if (s_pcapOpen) { s_pcap.flush(); s_pcap.close(); s_pcapOpen = false; }
}

bool Tap::begin() {
    WiFi.disconnect();
    delay(100);
    esp_wifi_set_promiscuous(true);
    wifi_promiscuous_filter_t filt;
    filt.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT | WIFI_PROMIS_FILTER_MASK_DATA;
    esp_wifi_set_promiscuous_filter(&filt);
    esp_wifi_set_promiscuous_rx_cb(promiscCb);
    esp_wifi_set_channel(_ch, WIFI_SECOND_CHAN_NONE);
    return true;
}

void Tap::stop() {
    esp_wifi_set_promiscuous(false);
}

void Tap::lockChannel(uint8_t ch) {
    if (ch < 1 || ch > 13) return;
    _ch = ch;
    esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
}

void Tap::hop(uint16_t ms) {
    for (uint8_t c = 1; c <= 13; c++) {
        esp_wifi_set_channel(c, WIFI_SECOND_CHAN_NONE);
        _ch = c;
        uint32_t t0 = millis();
        while (millis() - t0 < ms) delay(5);
    }
}

void Tap::clearPcap() {
    if (s_pcapOpen) { s_pcap.close(); s_pcapOpen = false; }
    LittleFS.remove("/cap.pcap");
    _pcapBytes = 0;
    _hashN = 0;
    LittleFS.remove("/hashes.txt");
}

void Tap::loop() {
    if (s_tail == s_head) return;

    if (!s_pcapOpen) {
        bool fresh = !LittleFS.exists("/cap.pcap");
        s_pcap = LittleFS.open("/cap.pcap", "a");
        if (!s_pcap) return;
        s_pcapOpen = true;
        if (fresh) { pcapHeader(s_pcap); _pcapBytes = 24; }
    }
    if (pcapFull()) { s_pcap.close(); s_pcapOpen = false; return; }

    Slot& s = s_ring[s_tail];
    uint8_t rh[8] = { 0, 0, 8, 0, 0, 0, 0, 0 };
    uint32_t ts = millis() / 1000;
    uint32_t usec = (millis() % 1000) * 1000;
    uint32_t incl = s.len + 8;

    s_pcap.write((const uint8_t*)&ts, 4);
    s_pcap.write((const uint8_t*)&usec, 4);
    s_pcap.write((const uint8_t*)&incl, 4);
    s_pcap.write((const uint8_t*)&incl, 4);
    s_pcap.write(rh, 8);
    s_pcap.write(s.data, s.len);
    _pcapBytes += 16 + 8 + s.len;

    s_tail = (s_tail + 1) % RING_SLOTS;
}



