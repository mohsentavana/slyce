#pragma once
#include <Arduino.h>
#include "config.h"

class HwUi {
public:
    void begin();
    void tick();
    void setPhase(const char* p) { _phase = p; }
    void beep(uint16_t f, uint16_t ms);
    void flash();

private:
    void draw();
    const char* _phase = "idle";
    bool     _oled = false;
    uint32_t _lastDraw = 0;
    uint32_t _flashAt = 0;
    uint32_t _beepUntil = 0;
};

extern HwUi gUi;
