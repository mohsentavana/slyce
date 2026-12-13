#include "web.h"
#include "tap.h"
#include "ap.h"
#include "store.h"
#include <WiFi.h>
#include <LittleFS.h>

Web gWeb;
static WebServer srv(80);

static void sendStatus() {
    String j = "{\"fw\":\"" FW_NAME " " FW_VERSION "\",\"aps\":" + String(gAps.count()) +
               ",\"frames\":" + String(gTap.frames()) +
               ",\"hashes\":" + String(gTap.hashCount()) +
               ",\"pmkid\":" + String(gTap.havePmkid() ? 1 : 0) +
               ",\"hs\":" + String(gTap.haveHandshake() ? 1 : 0) +
               ",\"pcap\":" + String(gTap.pcapBytes()) +
               ",\"target\":\"";
    if (gAps.selected()) j += String(gAps.target().ssid);
    j += "\",\"lines\":[";
    for (uint8_t i = 0; i < gTap.hashCount(); i++) {
        if (i) j += ',';
        j += '"';
        j += gTap.hash(i)->text;
        j += '"';
    }
    j += "]}";
    srv.send(200, "application/json", j);
}

static void sendPage() {
    String p = "<!doctype html><meta charset=utf-8><title>SLYCE</title>"
               "<style>body{background:#0b0f14;color:#dbe3ec;font:13px ui-monospace,monospace;padding:16px}"
               "a{color:#5ef2b0}h1{font:600 15px system-ui;color:#5ef2b0}"
               ".h{color:#ffd479;word-break:break-all;margin:4px 0}</style>"
               "<h1>SLYCE // capture</h1>"
               "<p><a href=/cap.pcap>cap.pcap</a> &middot; "
               "<a href=/hashes.txt>hashes.txt</a> &middot; "
               "<a href=/status.json>status.json</a></p><div id=l></div>"
               "<script>async function t(){const d=await (await fetch('/status.json')).json();"
               "document.getElementById('l').innerHTML=d.lines.map(x=>`<div class=h>${x}</div>`).join('')"
               "+`<p>aps ${d.aps} &middot; frames ${d.frames} &middot; hashes ${d.hashes} &middot; target ${d.target}</p>`}"
               "t();setInterval(t,3000)</script><p style=color:#3b4a5c>T.me/Tavana &middot; tavana.top</p>";
    srv.send(200, "text/html", p);
}

static void sendPcap() {
    gTap.flushPcap();
    if (!LittleFS.exists("/cap.pcap")) { srv.send(404, "text/plain", "no capture"); return; }
    File f = LittleFS.open("/cap.pcap", "r");
    srv.sendHeader("Content-Disposition", "attachment; filename=cap.pcap");
    srv.streamFile(f, "application/vnd.tcpdump.pcap");
    f.close();
}

static void sendHashes() {
    if (!LittleFS.exists("/hashes.txt")) { srv.send(404, "text/plain", "none"); return; }
    File f = LittleFS.open("/hashes.txt", "r");
    srv.streamFile(f, "text/plain");
    f.close();
}

static void handleClear() {
    if (srv.arg("t") != WEB_TOKEN) { srv.send(403, "text/plain", "no"); return; }
    gTap.clearPcap();
    srv.send(200, "text/plain", "cleared");
}

void Web::begin() {
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAPConfig(AP_IP, AP_IP, AP_MASK);
    WiFi.softAP(AP_SSID, NULL, AP_CHANNEL, 0, 4);

    srv.on("/", sendPage);
    srv.on("/status.json", sendStatus);
    srv.on("/cap.pcap", sendPcap);
    srv.on("/hashes.txt", sendHashes);
    srv.on("/clear", handleClear);
    srv.onNotFound(sendPage);
    srv.begin();
    Serial.printf("[web] http://%s/\n", WiFi.softAPIP().toString().c_str());
}

void Web::loop() { srv.handleClient(); }

