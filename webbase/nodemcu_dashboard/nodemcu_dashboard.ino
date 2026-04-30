/*
	NodeMCU Web Dashboard + Serial bridge to UNO
	- Serves a simple web dashboard (HTML embedded)
	- WebSocket broadcasts UNO serial lines to browser
	- REST endpoints to send commands to UNO: /open /close /lock /unlock /pin
	- Edit `WIFI_SSID` and `WIFI_PASS` below for STA mode; if empty, sketch starts AP.

	Wiring notes:
	- Connect UNO TX -> NodeMCU D2 (GPIO4)
	- Connect UNO RX -> NodeMCU D3 (GPIO0)
	- Common GND required between UNO and NodeMCU
	- Use baud 9600 between UNO and NodeMCU (unoSerial)

	Upload: select board NodeMCU 1.0 (ESP-12E) and upload to your NodeMCU COM port.
*/

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <WebSocketsServer.h>
#include <SoftwareSerial.h>

// --- CONFIG ---
const char* WIFI_SSID = ""; // put SSID here for STA mode, leave empty to start AP
const char* WIFI_PASS = ""; // put PASS here (if SSID set)
const char* AP_SSID = "SmartDoorAP"; // fallback AP
const char* AP_PASS = "smarthub123";

// UNO serial pins on NodeMCU (matches your wiring)
#define UNO_RX_PIN D2 // NodeMCU receives here (connect to UNO TX)
#define UNO_TX_PIN D3 // NodeMCU transmits here (connect to UNO RX)
SoftwareSerial unoSerial(UNO_RX_PIN, UNO_TX_PIN); // RX, TX
const long UNO_BAUD = 9600;

ESP8266WebServer server(80);
WebSocketsServer websockets = WebSocketsServer(81);

String lastLine = "";

// Embedded dashboard HTML (served at / )
const char index_html[] PROGMEM = R"rawliteral(
<!doctype html>
<html>
<head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Smart Door Dashboard</title>
<style>body{font-family:Arial;padding:12px}button{margin:4px;padding:8px}</style>
</head>
<body>
	<h2>Smart Door Dashboard</h2>
	<div id="status">Connecting...</div>
	<div>
		<button onclick="sendCmd('/open')">Open Door</button>
		<button onclick="sendCmd('/close')">Close Door</button>
		<button onclick="sendCmd('/unlock')">Unlock</button>
		<button onclick="sendCmd('/lock')">Lock</button>
	</div>
	<div style="margin-top:10px">
		<input id="pin" placeholder="Enter PIN" maxlength="8"> <button onclick="sendPin()">Send PIN</button>
	</div>
	<pre id="log" style="height:200px;overflow:auto;border:1px solid #ccc;padding:8px;margin-top:12px"></pre>

<script>
	const logEl = document.getElementById('log');
	const statusEl = document.getElementById('status');
	function append(s){ logEl.textContent += s + '\n'; logEl.scrollTop = logEl.scrollHeight; }
	function sendCmd(path){ fetch(path).then(r=>r.json()).then(j=>append('-> ' + JSON.stringify(j))).catch(e=>append('ERR '+e)); }
	function sendPin(){ const v = document.getElementById('pin').value; fetch('/pin', {method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify({pin:v})}).then(r=>r.json()).then(j=>append('-> '+JSON.stringify(j))); }

	let ws = new WebSocket('ws://' + location.hostname + ':81/');
	ws.onopen = ()=>{ statusEl.textContent = 'WebSocket connected to ' + location.hostname; append('WS connected'); };
	ws.onmessage = (ev)=>{ append('<- ' + ev.data); }
	ws.onclose = ()=>{ statusEl.textContent = 'WebSocket disconnected'; append('WS closed'); setTimeout(()=>location.reload(),3000); };
	ws.onerror = (e)=>{ append('WS error'); };
</script>
</body>
</html>
)rawliteral";

void sendToUNO(const String &cmd){
	unoSerial.println(cmd);
}

void handleRoot(){
	server.send_P(200, "text/html", index_html);
}

void handleQuickCmd(const String &cmd){
	sendToUNO(cmd);
	server.send(200, "application/json", String("{\"sent\":\"") + cmd + "\"}");
}

void handlePin(){
	if (server.method() != HTTP_POST){ server.send(405); return; }
	String body = server.arg(0);
	// Expected body: {"pin":"1234"}
	int p = body.indexOf("pin");
	String pin = "";
	if (p >= 0){
		int q = body.indexOf(':', p);
		if (q>=0){ int s = body.indexOf('"', q); int e = body.indexOf('"', s+1); if (s>=0 && e>0) pin = body.substring(s+1,e); }
	}
	if (pin.length()>0){ sendToUNO(String("PIN:") + pin); server.send(200, "application/json", String("{\"pin_sent\":\"")+pin+"\"}"); }
	else server.send(400, "application/json", "{\"error\":\"no pin\"}");
}

void setupServer(){
	server.on("/", handleRoot);
	server.on("/open", [](){ handleQuickCmd("OPEN"); });
	server.on("/close", [](){ handleQuickCmd("CLOSE"); });
	server.on("/lock", [](){ handleQuickCmd("LOCK"); });
	server.on("/unlock", [](){ handleQuickCmd("UNLOCK"); });
	server.on("/light/on", [](){ handleQuickCmd("LIGHTON"); });
	server.on("/light/off", [](){ handleQuickCmd("LIGHTOFF"); });
	server.on("/pin", handlePin);
	server.begin();
	websockets.begin();
}

void onWsEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length) {
	if (type == WStype_TEXT){
		// receive commands from browser websocket and forward to UNO
		String msg = String((char*)payload);
		sendToUNO(msg);
	}
}

void setup() {
	Serial.begin(115200);
	delay(100);
	Serial.println();
	Serial.println("NodeMCU Dashboard starting...");

	// UNO serial
	unoSerial.begin(UNO_BAUD);

	// WiFi
	if (strlen(WIFI_SSID) > 0){
		WiFi.mode(WIFI_STA);
		WiFi.begin(WIFI_SSID, WIFI_PASS);
		Serial.print("Connecting to WiFi");
		unsigned long start = millis();
		while (WiFi.status() != WL_CONNECTED && millis() - start < 15000){ Serial.print('.'); delay(500); }
		if (WiFi.status() == WL_CONNECTED){
			Serial.println(); Serial.print("Connected, IP="); Serial.println(WiFi.localIP());
		} else {
			Serial.println(); Serial.println("Failed to join, starting AP");
			WiFi.mode(WIFI_AP);
			WiFi.softAP(AP_SSID, AP_PASS);
			Serial.print("AP IP="); Serial.println(WiFi.softAPIP());
		}
	} else {
		WiFi.mode(WIFI_AP);
		WiFi.softAP(AP_SSID, AP_PASS);
		Serial.print("AP IP="); Serial.println(WiFi.softAPIP());
	}

	setupServer();
	websockets.onEvent(onWsEvent);

	Serial.println("Ready");
}

String rxBuf = "";

void loop() {
	server.handleClient();
	websockets.loop();

	// Read lines from UNO serial and broadcast to websockets
	while (unoSerial.available()){
		char c = (char)unoSerial.read();
		if (c == '\r') continue;
		if (c == '\n'){
			if (rxBuf.length()>0){
				lastLine = rxBuf;
				Serial.println("UNO: " + rxBuf);
				websockets.broadcastTXT(rxBuf);
				rxBuf = "";
			}
		} else rxBuf += c;
	}
}
