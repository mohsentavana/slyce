<div align="center">

# SLYCE

**A pocket 802.11 audit console on a $4 ESP32.**
Captures PMKIDs and WPA2 handshakes, writes hashcat 22000 lines, serves them over Wi-Fi.

`PMKID` · `4-way handshake` · `hashcat 22000` · `clientless` · `2.4 GHz`

[![Telegram](https://img.shields.io/badge/Telegram-@Tavana-26A5E4?logo=telegram&logoColor=white)](https://t.me/Tavana)
[![Site](https://img.shields.io/badge/tavana.top-5EF2B0?logo=firefox&logoColor=black)](https://tavana.top)
[![License](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/ESP32-WROOM--32-red)]()

</div>

---

## What this is

SLYCE turns an ESP32-WROOM-32 into a standalone Wi-Fi audit tool. No laptop, no
external radio, no soldering. You scan, you pick a network, it captures the
material that hashcat needs to recover the PSK, and it hands it to you over its
own web page.

Two capture paths:

| path | what it needs | what it produces |
|---|---|---|
| **PMKID** | nothing — no client on the target | `WPA*01*...` line |
| **Handshake** | any client that reconnects (deauth forces it) | `WPA*02*...` line |

Both are the material hashcat wants for `-m 22000`. The password itself comes
from hashcat on a real machine — an ESP32 cannot brute-force WPA2 in any useful
time, and any tool that claims otherwise is lying to you.

---

## Hardware

One ESP32 devkit, USB cable. Optional: SSD1306 OLED on 21/22, buzzer on 27.

| pin | use |
|---|---|
| 2 | status LED |
| 27 | buzzer |
| 21 / 22 | I2C OLED, SSD1306 128x64, auto-detected |
| USB | power + console at 115200 |

---

## Quick start

### Flash the prebuilt image

```bash
pip install esptool
esptool --chip esp32 --port COM7 write-flash 0x0 slyce-1.0-merged.bin
```

That single file contains the bootloader, the partition table and the app.
Or build it yourself:

```powershell
cd wifi-audit
.\build.ps1              # installs the toolchain, compiles, flashes, opens the console
.\build.ps1 -BuildOnly   # just the binary
```

### Use it

```
scan                # sweep 1-13, list what is in the air
select 2            # or: select MyNetwork
info                # channel, BSSID, RSN length, WPS flag
pmkid 45            # clientless, phantom association, up to 45 s
hs 60               # deauth + wait for a real handshake
hashes              # what it caught
```

Then on the PC:

```powershell
.\crack.ps1                       # fetches the capture, converts, runs hashcat
.\crack.ps1 -Wordlist .\rockyou.txt -Rules best64
```

`crack.ps1` pulls `/cap.pcap` and `/hashes.txt` from `http://10.0.0.1/`, runs
`hcxpcapngtool` when a pcap is present, and hands the result to hashcat. The
recovered PSK is printed and written next to the capture.

### Live panel

While the board runs it hosts its own AP:

```
SSID  SLYCE        (open)
URL   http://10.0.0.1/
```

`/cap.pcap`, `/hashes.txt`, `/status.json` — the panel auto-refreshes and shows
every line the board has produced.

---

## How it works

### PMKID, clientless

A PMKID arrives in message 1 of the 4-way handshake, before any password is
involved. The AP computes it as `HMAC-SHA1-128(PMK, "PMK Name" || AP || STA)`
and only sends it to a station that is negotiating. SLYCE becomes that station:

1. lock the radio to the target channel
2. send an open-system **authentication** frame from a random address
3. send an **association request** that carries the AP's own RSN IE, so the AP
   believes the client supports the same cipher suite
4. the AP answers with **EAPOL message 1**, and modern APs attach the PMKID in
   a vendor KDE: `dd 14 00 0f ac 04` + 16 bytes
5. the parser lifts those 16 bytes and formats a `WPA*01` line

No client has to be online. That is why PMKID is the interesting one: a network
with nobody attached still gives up the material.

### Handshake

For APs that do not emit a PMKID, SLYCE falls back to the classic route:

1. broadcast deauth spoofed as the AP, to force a reconnect
2. promiscuous capture, filtering data frames that carry `88 8e`
3. read the EAPOL-Key key-info flags to classify M1 / M2 / M4
4. pair the ANONCE from M1 with the MIC and SNonce from M2
5. emit `WPA*02` with the EAPOL body and the MIC field zeroed

Everything is also written to a real `pcap` (radiotap, linktype 127) so you can
feed it to hcxtools or Wireshark instead.

### 22000 format

```
WPA*01*PMKID*AP_MAC*STA_MAC*ESSID***
WPA*02*MIC*AP_MAC*STA_MAC*ESSID*ANONCE*EAPOL*MESSAGEPAIR
```

Lowercase hex, no separators, MACs in the same byte order you see in a scan.
`test/check22000.py` validates the grammar field by field, so a malformed line
never reaches hashcat.

---

## Verified on the bench

```
[st] aps=3 target=- ch=1 frames=0 hashes=0 pcap=0 heap=225k
-- selftest
[hash] WPA*01*00112233445566778899aabbccddeeff*aabbcc001122*021122334455*544553544e4554***
[hash] WPA*02*90919293...*aabbcc001122*021122334455*544553544e4554*2021...3f*0203005f...*00
    2 valid, 0 invalid        (test/check22000.py)
```

- scan, IE parsing, RSN extraction: live APs on 2.4 GHz
- promiscuous capture + pcap writer: frame landed, header, radiotap, records
- web panel, `/status.json`, `/hashes.txt`, `/cap.pcap`: served and parsed
- 22000 lines: grammar checked field by field

What it still needs: a real target on your bench for the PMKID round-trip.
Point it at a router you own, run `pmkid 60`, then `crack.ps1`.

---

## Repo map

```
wifi-audit/
  wifi-audit.ino     setup, console, attack orchestration
  config.h           pins, limits, AP identity
  ap.h / ap.cpp      beacon and probe-response parser, target table
  tap.h / tap.cpp    promiscuous tap, EAPOL parser, pcap writer, 22000 builder
  attack.h/.cpp      phantom association frames, deauth
  web.h / web.cpp    capture server and live panel
  hwui.h / hwui.cpp  OLED, LED, buzzer
  store.h/.cpp       event log
  selftest.h         synthetic capture used to prove the hash formatting
  build.ps1          toolchain + compile + flash
  crack.ps1          fetch, convert, crack
  test/              console driver, 22000 validator
  release/           merged flash image
```

---

## Limits, stated plainly

- **2.4 GHz only.** The radio is single-band, no 5 GHz, no 6 GHz.
- **No WPA3 dictionary attack.** SAE is not crackable by wordlist; the tool
  captures WPA2 material and says so.
- **The board does not crack.** It captures. hashcat on a GPU does the rest.
- **PMKID depends on the AP.** Some vendors never send it; then it is the
  handshake path.
- **WPS is out of scope in 1.0.** Pixie Dust is the next module.

---

## Legal

Run this against networks you own or have written permission to test. Capturing
someone else's handshake is illegal in most countries regardless of what you do
with it afterwards.

---

<div align="center">

### ساختش با من بود — همکاری می‌خواهی؟

**از برنامه‌نویسی تا هک و امنیت و طراحی.**
پروژه‌ات را بفرست، از ایده تا دیپلوی.

| | |
|---|---|
| سایت | [tavana.top](https://tavana.top) |
| تلگرام | [@Tavana](https://t.me/Tavana) |

اگر این پروژه به کارت آمد، ستاره بده و برای پروژهٔ بعدی پیام بده.
**I take projects: firmware, security tooling, full-stack, design.**

</div>
