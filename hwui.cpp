#include "hwui.h"
#include "tap.h"
#include "ap.h"
#include "store.h"
#include <Wire.h>
#include <U8g2lib.h>
#include <WiFi.h>

HwUi gUi;
static U8G2* g = nullptr;

void HwUi::begin() {
    pinMode(PIN_LED, OUTPUT);
    digitalWrite(PIN_LED, LOW);
    ledcSetup(2, 2000, 8);
    ledcAttachPin(PIN_BUZZER, 2);
    ledcWrite(2, 0);

    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    Wire.setClock(400000);
    Wire.beginTransmission(0x3C);
    if (Wire.endTransmission() == 0) {
        g = new U8G2_SSD1306_128X64_NONAME_F_HW_I2C(U8G2_R0, U8X8_PIN_NONE);
        g->begin();
        _oled = true;
    }
    Serial.printf("[ui] oled %s\n", _oled ? "ok" : "absent");
}

void HwUi::beep(uint16_t f, uint16_t ms) {
    ledcSetup(2, f, 8);
    ledcWrite(2, 120);
    _beepUntil = millis() + ms;
}

void HwUi::flash() {
    analogWrite(PIN_LED, 255);
    _flashAt = millis();
}

void HwUi::draw() {
    if (!g) return;
    g->clearBuffer();
    g->setFont(u8g2_font_5x7_tf);
    g->drawStr(0, 7, FW_NAME " " FW_VERSION);
    g->drawStr(96, 7, _phase);
    g->drawHLine(0, 9, 128);

    g->setFont(u8g2_font_6x10_tf);
    char l[40];
    snprintf(l, sizeof(l), "aps %u  ch %u", gAps.count(), gTap.channel());
    g->drawStr(0, 21, l);
    snprintf(l, sizeof(l), "frames %lu", (unsigned long)gTap.frames());
    g->drawStr(0, 32, l);
    snprintf(l, sizeof(l), "hashes %u", gTap.hashCount());
    g->drawStr(0, 43, l);
    if (gAps.selected()) {
        snprintf(l, sizeof(l), "target %.14s", gAps.target().ssid);
        g->drawStr(0, 54, l);
    }
    g->drawStr(0, 64, gStore.last());
    g->sendBuffer();
}

void HwUi::tick() {
    uint32_t now = millis();
    if (_beepUntil && (int32_t)(now - _beepUntil) >= 0) {
        ledcWrite(2, 0);
        _beepUntil = 0;
    }
    if (_flashAt && now - _flashAt > 120) {
        analogWrite(PIN_LED, 40);
        _flashAt = 0;
    }
    if (!_flashAt && !_beepUntil) analogWrite(PIN_LED, 22);

    if (now - _lastDraw < 150) return;
    _lastDraw = now;
    draw();
}

