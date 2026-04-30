#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <SoftwareSerial.h>

// --------- Access point config ---------
const char *AP_SSID = "SmartDoorLock";
const char *AP_PASS = "12345678";

// D6 = RX from UNO D3 (divider), D5 = TX to UNO D2
SoftwareSerial unoSerial(D6, D5);
ESP8266WebServer server(80);

String doorState = "UNKNOWN";
String lockState = "UNKNOWN";
String motionState = "UNKNOWN";
String pinLen = "Unknown";
String lastEvent = "Booting";
String alarmState = "0";
String lineBuffer = "";

unsigned long lastStatusPoll = 0;

const char DASHBOARD_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1.0" />
  <title>Smart Door Lock Dashboard</title>
  <style>
    :root {
      --bg: #eef3f7;
      --surface: #ffffff;
      --surface-soft: #f8fbff;
      --ink: #0b1622;
      --muted: #4a6077;
      --line: #d2dfed;
      --accent: #007f8f;
      --accent-2: #0059b2;
      --ok: #198754;
      --danger: #c62828;
      --warn: #d97706;
      --violet: #4f46e5;
      --shadow: 0 24px 60px rgba(18, 52, 86, 0.14);
    }

    * { box-sizing: border-box; margin: 0; padding: 0; }

    body {
      min-height: 100vh;
      font-family: Arial, Helvetica, sans-serif;
      background: var(--bg);
      color: var(--ink);
      padding: 18px 14px;
      display: flex;
      justify-content: center;
      align-items: center;
    }

    .panel {
      width: min(980px, 100%);
      background: linear-gradient(145deg, rgba(255,255,255,0.92), rgba(255,255,255,0.98));
      border: 1px solid var(--line);
      border-radius: 26px;
      box-shadow: var(--shadow);
      overflow: hidden;
    }

    .header {
      padding: 24px 24px 14px;
      border-bottom: 1px solid var(--line);
      background: linear-gradient(90deg, rgba(0, 127, 143, 0.06), rgba(0, 89, 178, 0.03));
    }

    .title { font-size: clamp(1.3rem, 2.8vw, 1.95rem); font-weight: 800; letter-spacing: -0.03em; }
    .subtitle { color: var(--muted); margin-top: 9px; line-height: 1.45; font-size: 0.94rem; max-width: 70ch; }

    .content { display: grid; gap: 16px; padding: 18px 24px 24px; }
    .stats { display: grid; gap: 12px; grid-template-columns: repeat(5, minmax(0, 1fr)); }
    .stat-card { border: 1px solid var(--line); background: var(--surface-soft); border-radius: 14px; padding: 12px; }
    .stat-title { font-size: 0.76rem; text-transform: uppercase; letter-spacing: 0.08em; color: var(--muted); margin-bottom: 8px; }
    .stat-value { font-size: 1rem; font-weight: 700; color: var(--ink); word-break: break-word; }

    .actions { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 10px; }
    .section-card { border: 1px solid var(--line); background: linear-gradient(180deg, #ffffff, #f7fbff); border-radius: 18px; padding: 16px; }
    .section-head { display: flex; justify-content: space-between; gap: 10px; align-items: center; margin-bottom: 12px; flex-wrap: wrap; }
    .section-title { font-size: 1rem; font-weight: 800; }
    .section-note { color: var(--muted); font-size: 0.84rem; }
    .pin-grid { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 10px; }
    .field { display: grid; gap: 8px; }
    .field label { color: var(--muted); font-size: 0.82rem; font-weight: 700; letter-spacing: 0.03em; text-transform: uppercase; }
    .field input { width: 100%; min-width: 0; }
    .pin-actions { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 10px; margin-top: 10px; }
    .meta { color: var(--muted); font-size: 0.83rem; display: flex; justify-content: space-between; gap: 8px; flex-wrap: wrap; }
    .pill { display: inline-flex; align-items: center; gap: 6px; padding: 4px 10px; border-radius: 999px; border: 1px solid var(--line); background: #fff; font-size: 0.78rem; color: var(--muted); }
    .pulse { width: 8px; height: 8px; border-radius: 50%; background: var(--warn); animation: pulse 1.4s ease-in-out infinite; }
    .status-box { border: 1px solid var(--line); border-radius: 14px; background: #f9fcff; padding: 14px; color: #15324d; white-space: pre-wrap; min-height: 120px; line-height: 1.45; font-size: 0.92rem; }
    button { border: none; border-radius: 12px; padding: 13px 18px; font-size: 0.94rem; font-weight: 700; cursor: pointer; transition: transform 0.2s ease, filter 0.2s ease, box-shadow 0.2s ease; }
    button:hover { transform: translateY(-1px); filter: brightness(1.04); box-shadow: 0 8px 20px rgba(12, 41, 69, 0.16); }
    button:active { transform: translateY(0); }
    .open { background: linear-gradient(135deg, #1a9b63, #198754); color: #fff; }
    .close { background: linear-gradient(135deg, #d43b3b, #b91c1c); color: #fff; }
    .update { background: linear-gradient(135deg, var(--accent), var(--accent-2)); color: #fff; }
    .alt { background: linear-gradient(135deg, #2563eb, #1d4ed8); color: #fff; }
    .violet { background: linear-gradient(135deg, var(--violet), #312e81); color: #fff; }
    input { flex: 1; min-width: 0; border-radius: 12px; border: 1px solid var(--line); background: #fff; padding: 12px; font-size: 0.95rem; outline: none; transition: box-shadow 0.2s ease, border-color 0.2s ease; }
    input:focus { border-color: var(--accent); box-shadow: 0 0 0 3px rgba(0, 127, 143, 0.16); }

    @keyframes pulse { 0% { opacity: 0.38; transform: scale(0.9); } 50% { opacity: 1; transform: scale(1); } 100% { opacity: 0.38; transform: scale(0.9); } }
    @media (max-width: 860px) { .stats, .actions, .pin-grid, .pin-actions { grid-template-columns: 1fr; } }
    @media (max-width: 600px) { .header, .content { padding-left: 16px; padding-right: 16px; } .meta { flex-direction: column; align-items: flex-start; } }
  </style>
</head>
<body>
  <section class="panel">
    <header class="header">
      <h1 class="title">Smart Door Lock Dashboard</h1>
      <p class="subtitle">Control the door, lock, PIN, RFID, fingerprint, and motion state from one page.</p>
    </header>

    <main class="content">
      <section class="stats">
        <article class="stat-card"><p class="stat-title">Door</p><p class="stat-value" id="doorState">Unknown</p></article>
        <article class="stat-card"><p class="stat-title">Lock</p><p class="stat-value" id="lockState">Unknown</p></article>
        <article class="stat-card"><p class="stat-title">Motion</p><p class="stat-value" id="motionState">Unknown</p></article>
        <article class="stat-card"><p class="stat-title">Last Event</p><p class="stat-value" id="lastEvent">Waiting for device...</p></article>
        <article class="stat-card"><p class="stat-title">PIN Length</p><p class="stat-value" id="pinLen">Unknown</p></article>
      </section>

      <div class="actions">
        <button class="open" onclick="sendCmd('open')">Open Door</button>
        <button class="alt" onclick="sendCmd('unlock')">Unlock</button>
        <button class="close" onclick="sendCmd('close')">Close Door</button>
        <button class="close" onclick="sendCmd('lock')">Lock</button>
      </div>

      <section class="section-card">
        <div class="section-head">
          <div>
            <div class="section-title">PIN Control</div>
            <div class="section-note">Use 4-8 digits. The new PIN is saved in EEPROM on the UNO.</div>
          </div>
          <span class="pill">Web PIN tools</span>
        </div>

        <div class="pin-grid">
          <div class="field"><label for="pinValue">Enter PIN</label><input type="text" id="pinValue" inputmode="numeric" placeholder="1234" maxlength="8" /></div>
          <div class="field"><label for="newPinValue">New PIN</label><input type="text" id="newPinValue" inputmode="numeric" placeholder="5678" maxlength="8" /></div>
        </div>

        <div class="pin-actions">
          <button class="violet" onclick="unlockWithPin()">Unlock with PIN</button>
          <button class="update" onclick="changePin()">Update PIN</button>
        </div>
      </section>

      <div id="status" class="status-box">Waiting for device...</div>
      <div class="meta">
        <span class="pill"><span class="pulse"></span> Auto-refresh every 2 seconds</span>
        <span id="updateAt">Last update: --:--:--</span>
      </div>
    </main>
  </section>

  <script>
    const DEFAULT_API_BASE = window.location.protocol === 'http:' || window.location.protocol === 'https:'
      ? window.location.origin
      : 'http://192.168.4.1';
    let previousAlarm = '0';

    function playAlarmBeep() {
      const AudioCtx = window.AudioContext || window.webkitAudioContext;
      if (!AudioCtx) return;
      const ctx = new AudioCtx();
      const osc = ctx.createOscillator();
      const gain = ctx.createGain();
      osc.type = 'square';
      osc.frequency.value = 880;
      gain.gain.setValueAtTime(0.0001, ctx.currentTime);
      gain.gain.exponentialRampToValueAtTime(0.22, ctx.currentTime + 0.02);
      gain.gain.exponentialRampToValueAtTime(0.0001, ctx.currentTime + 0.25);
      osc.connect(gain);
      gain.connect(ctx.destination);
      osc.start();
      osc.stop(ctx.currentTime + 0.26);
    }

    function normalizeBase(url) {
      return url.trim().replace(/\/+$/, '');
    }

    function getApiBase() {
      return DEFAULT_API_BASE;
    }

    function apiUrl(path) {
      return normalizeBase(getApiBase()) + path;
    }

    function parseStatus(raw) {
      const lines = raw.split('\n');
      const map = {};
      lines.forEach((line) => {
        const idx = line.indexOf('=');
        if (idx > -1) {
          const key = line.slice(0, idx).trim();
          const value = line.slice(idx + 1).trim();
          map[key] = value;
        }
      });
      return map;
    }

    function setClockStamp() {
      document.getElementById('updateAt').textContent = 'Last update: ' + new Date().toLocaleTimeString();
    }

    function renderStatus(raw) {
      document.getElementById('status').textContent = raw;
      const data = parseStatus(raw);
      document.getElementById('doorState').textContent = data.door || 'Unknown';
      document.getElementById('lockState').textContent = data.lock || 'Unknown';
      document.getElementById('motionState').textContent = data.motion || 'Unknown';
      document.getElementById('lastEvent').textContent = data.last || 'No events';
      document.getElementById('pinLen').textContent = data.pinlen || 'Unknown';
      const currentAlarm = data.alarm || '0';
      if (currentAlarm === '1' && previousAlarm !== '1') playAlarmBeep();
      previousAlarm = currentAlarm;
      document.getElementById('status').style.background = (data.door === 'OPEN' || data.door === 'UNLOCKED') ? '#f3fff8' : '#f9fcff';
      setClockStamp();
    }

    function sendCmd(cmd) {
      fetch(apiUrl('/' + cmd), { cache: 'no-store' })
        .then((res) => res.text())
        .then(renderStatus)
        .catch(() => renderStatus('door=UNKNOWN\nlock=UNKNOWN\nmotion=UNKNOWN\nlast=Device not reachable'));
    }

    function unlockWithPin() {
      const value = document.getElementById('pinValue').value.trim();
      fetch(apiUrl('/pin?value=' + encodeURIComponent(value)), { cache: 'no-store' })
        .then((res) => res.text())
        .then(renderStatus)
        .catch(() => renderStatus('door=UNKNOWN\nlock=UNKNOWN\nmotion=UNKNOWN\nlast=Device not reachable'));
    }

    function changePin() {
      const value = document.getElementById('newPinValue').value.trim();
      fetch(apiUrl('/setpin?value=' + encodeURIComponent(value)), { cache: 'no-store' })
        .then((res) => res.text())
        .then(renderStatus)
        .catch(() => renderStatus('door=UNKNOWN\nlock=UNKNOWN\nmotion=UNKNOWN\nlast=Device not reachable'));
    }

    function refreshStatus() {
      fetch(apiUrl('/status'), { cache: 'no-store' })
        .then((res) => res.text())
        .then(renderStatus)
        .catch(() => renderStatus('door=UNKNOWN\nlock=UNKNOWN\nmotion=UNKNOWN\npinlen=Unknown\nlast=Waiting for ESP8266 web server'));
    }

    setInterval(refreshStatus, 2000);
    refreshStatus();
  </script>
</body>
</html>
)rawliteral";

void applyPair(const String &key, const String &value) {
  if (key == "door") {
    doorState = value;
  } else if (key == "lock") {
    lockState = value;
  } else if (key == "motion") {
    motionState = value;
  } else if (key == "pinlen") {
    pinLen = value;
  } else if (key == "last") {
    lastEvent = value;
  } else if (key == "alarm") {
    alarmState = value;
  }
}

void parseStatusLine(String line) {
  line.trim();
  if (line.length() == 0 || line.indexOf('=') < 0) {
    return;
  }

  int from = 0;
  while (from < line.length()) {
    int sep = line.indexOf(';', from);
    String token = sep == -1 ? line.substring(from) : line.substring(from, sep);

    int eq = token.indexOf('=');
    if (eq > 0) {
      String key = token.substring(0, eq);
      String value = token.substring(eq + 1);
      key.trim();
      value.trim();
      applyPair(key, value);
    }

    if (sep == -1) {
      break;
    }
    from = sep + 1;
  }
}

void readUnoLines(unsigned long timeoutMs) {
  unsigned long start = millis();

  while (millis() - start < timeoutMs) {
    while (unoSerial.available()) {
      char c = (char)unoSerial.read();
      if (c == '\n') {
        String line = lineBuffer;
        lineBuffer = "";
        parseStatusLine(line);
      } else if (c != '\r') {
        lineBuffer += c;
        if (lineBuffer.length() > 180) {
          lineBuffer = "";
        }
      }
    }
    yield();
  }
}

String renderStatusMultiline() {
  String out = "door=" + doorState + "\n";
  out += "lock=" + lockState + "\n";
  out += "motion=" + motionState + "\n";
  out += "pinlen=" + pinLen + "\n";
  out += "alarm=" + alarmState + "\n";
  out += "last=" + lastEvent;
  return out;
}

String askUno(const String &cmd) {
  unoSerial.println(cmd);
  readUnoLines(260);
  return renderStatusMultiline();
}

void sendTextResponse(const String &body) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "text/plain", body);
}

void handleRoot() {
  server.sendHeader("Cache-Control", "no-store");
  server.send_P(200, "text/html", DASHBOARD_HTML);
}

void handleStatus() {
  sendTextResponse(askUno("STATUS"));
}

void handleOpen() {
  sendTextResponse(askUno("OPEN"));
}

void handleClose() {
  sendTextResponse(askUno("CLOSE"));
}

void handleUnlock() {
  sendTextResponse(askUno("UNLOCK"));
}

void handleLock() {
  sendTextResponse(askUno("LOCK"));
}

void handlePin() {
  if (!server.hasArg("value")) {
    server.send(400, "text/plain", "missing value");
    return;
  }
  sendTextResponse(askUno("PIN:" + server.arg("value")));
}

void handleSetPin() {
  if (!server.hasArg("value")) {
    server.send(400, "text/plain", "missing value");
    return;
  }
  sendTextResponse(askUno("SETPIN:" + server.arg("value")));
}

void handleMotion() {
  String response = "motion=" + motionState;
  sendTextResponse(response);
}

void handleLightOn() {
  sendTextResponse(askUno("LIGHTON"));
}

void handleLightOff() {
  sendTextResponse(askUno("LIGHTOFF"));
}

void connectWiFi() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
  Serial.println();
  Serial.print("AP started: ");
  Serial.println(AP_SSID);
  Serial.print("AP IP: ");
  Serial.println(WiFi.softAPIP());
}

void setupRoutes() {
  server.on("/", handleRoot);
  server.on("/status", handleStatus);
  server.on("/open", handleOpen);
  server.on("/close", handleClose);
  server.on("/unlock", handleUnlock);
  server.on("/lock", handleLock);
  server.on("/pin", handlePin);
  server.on("/setpin", handleSetPin);
  server.on("/motion", handleMotion);
  server.on("/lighton", handleLightOn);
  server.on("/lightoff", handleLightOff);
  server.begin();
}

void setup() {
  Serial.begin(115200);
  unoSerial.begin(9600);

  connectWiFi();
  setupRoutes();

  askUno("STATUS");
}

void loop() {
  server.handleClient();
  readUnoLines(4);

  if (millis() - lastStatusPoll > 2000) {
    lastStatusPoll = millis();
    askUno("STATUS");
  }
}
