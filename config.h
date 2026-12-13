#pragma once
#include <Arduino.h>

#define FW_NAME     "SLYCE"
#define FW_VERSION  "1.0"

// ------------------------------------------------------------------ pins
#define PIN_LED       2
#define PIN_BUZZER   27
#define PIN_FN        0
#define PIN_BTN_A    33
#define PIN_I2C_SDA  21
#define PIN_I2C_SCL  22

// ------------------------------------------------------------------ limits
#define MAX_APS          24
#define MAX_HASHES       12
#define RSN_MAX          80
#define FRAME_MAX       512
#define RING_SLOTS        8
#define PCAP_LIMIT    1400000UL
#define HOP_MS           220

// web console on the softAP
#define AP_SSID      "SLYCE"
#define AP_CHANNEL    6
#define AP_IP        IPAddress(10, 0, 0, 1)
#define AP_MASK      IPAddress(255, 255, 255, 0)
#define WEB_TOKEN    "slyce"

#define HASH_LEN        512
