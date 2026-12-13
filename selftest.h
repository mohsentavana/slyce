// Synthetic capture used to prove the 22000 formatting without touching a
// real network: one PMKID line, one handshake line, both printed and stored.
static void doSelfTest() {
    Serial.println("-- selftest");

    ApInfo ap;
    memset(&ap, 0, sizeof(ap));
    snprintf(ap.ssid, sizeof(ap.ssid), "TESTNET");
    const uint8_t bssid[6] = { 0xAA, 0xBB, 0xCC, 0x00, 0x11, 0x22 };
    memcpy(ap.bssid, bssid, 6);
    ap.channel = 6;
    ap.auth = 3;

    uint8_t sta[6] = { 0x02, 0x11, 0x22, 0x33, 0x44, 0x55 };
    uint8_t pmkid[16];
    for (uint8_t i = 0; i < 16; i++) pmkid[i] = (uint8_t)(i * 0x11);

    gTap.buildPmkidLine(ap, sta, pmkid);

    uint8_t m2[128];
    memset(m2, 0, sizeof(m2));
    m2[0] = 0x02; m2[1] = 0x03; m2[2] = 0x00; m2[3] = 0x5F;
    m2[4] = 0x02;
    m2[5] = 0x01; m2[6] = 0x0A;
    m2[7] = 0x00; m2[8] = 0x10;
    for (uint8_t i = 0; i < 8; i++) m2[9 + i] = i;
    for (uint8_t i = 0; i < 32; i++) m2[17 + i] = (uint8_t)(0x40 + i);
    for (uint8_t i = 0; i < 16; i++) m2[81 + i] = (uint8_t)(0x90 + i);
    m2[97] = 0x00; m2[98] = 0x00;

    uint8_t anonce[32];
    for (uint8_t i = 0; i < 32; i++) anonce[i] = (uint8_t)(0x20 + i);

    gTap.buildHsLine(ap, bssid, sta, anonce, m2, 99);

    printHashes();
    Serial.printf("-- selftest %u lines\n", gTap.hashCount());
}
