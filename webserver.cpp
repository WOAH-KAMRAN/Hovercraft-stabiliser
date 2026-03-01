#include "webserver.h"
#include <Preferences.h>
#include <ArduinoJson.h>
#include <stdarg.h>

static WebServer server(80);
static WebSocketsServer ws(81);
static Settings g_settings;
static Preferences prefs;
static char g_logBuffer[LOG_BUFFER_SIZE][128];
static int g_logHead = 0;
static int g_logCount = 0;
static portMUX_TYPE g_logMux = portMUX_INITIALIZER_UNLOCKED;

const char* html PROGMEM = R"(
<!DOCTYPE html>
<html>
<head>
<meta charset="UTF-8">
<title>Hovercraft Stabilizer</title>
<style>
body{font-family:Arial,sans-serif;margin:20px;}
.card{border:1px solid #ccc;padding:12px;margin:8px 0;border-radius:8px;}
.status{font-weight:bold;}
.ok{color:green;}
.fail{color:red;}
input[type=range]{width:100%%;}
label{display:block;margin:4px 0;}
#log{height:200px;overflow-y:auto;background:#f9f9f9;border:1px solid #ddd;padding:8px;font-family:monospace;font-size:12px;}
</style>
</head>
<body>
<h1>Hovercraft Stabilizer</h1>
<div class="card">
  <b>Status</b><br>
  RC: <span id="rcStatus" class="status">--</span><br>
  IMU: <span id="imuStatus" class="status">--</span><br>
  Loop Hz: <span id="loopHz">--</span><br>
</div>
<div class="card">
  <b>Telemetry</b><br>
  Gyro Z raw: <span id="gyroRaw">--</span><br>
  Gyro Z filt: <span id="gyroFilt">--</span><br>
  Correction: <span id="correction">--</span><br>
  Left PWM: <span id="pwmLeft">--</span><br>
  Right PWM: <span id="pwmRight">--</span><br>
  Loop dt (us): <span id="loopDt">--</span><br>
</div>
<div class="card">
  <b>Tuning</b><br>
  <label>Kd: <span id="kdVal">0.0</span></label>
  <input type="range" id="kd" min="0" max="10" step="0.1">
  <br>
  <label>Filter alpha: <span id="alphaVal">0.1</span></label>
  <input type="range" id="alpha" min="0" max="1" step="0.01">
  <br>
  <label>Stabilizer: <input type="checkbox" id="stab"></label>
</div>
<div class="card">
  <b>Live Log</b><br>
  <div id="log"></div>
</div>
<script>
const ws = new WebSocket('ws://' + location.host + ':81');
const logDiv = document.getElementById('log');
function log(msg) {
  const time = new Date().toLocaleTimeString();
  logDiv.innerHTML += time + ' ' + msg + '\\n';
  logDiv.scrollTop = logDiv.scrollHeight;
}
ws.onmessage = e => {
  const msg = JSON.parse(e.data);
  if (msg.type === 'telemetry') {
    document.getElementById('rcStatus').textContent = msg.rcValid ? 'OK' : 'LOST';
    document.getElementById('rcStatus').className = 'status ' + (msg.rcValid ? 'ok' : 'fail');
    document.getElementById('imuStatus').textContent = msg.imuValid ? 'OK' : 'FAIL';
    document.getElementById('imuStatus').className = 'status ' + (msg.imuValid ? 'ok' : 'fail');
    document.getElementById('loopHz').textContent = msg.loopHz.toFixed(1);
    document.getElementById('gyroRaw').textContent = msg.gyroZRaw.toFixed(2);
    document.getElementById('gyroFilt').textContent = msg.gyroZFilt.toFixed(2);
    document.getElementById('correction').textContent = msg.correction.toFixed(2);
    document.getElementById('pwmLeft').textContent = msg.pwmLeftUs;
    document.getElementById('pwmRight').textContent = msg.pwmRightUs;
    document.getElementById('loopDt').textContent = msg.loopDtUs;
  } else if (msg.type === 'settings') {
    document.getElementById('kd').value = msg.kd;
    document.getElementById('kdVal').textContent = msg.kd.toFixed(1);
    document.getElementById('alpha').value = msg.filterAlpha;
    document.getElementById('alphaVal').textContent = msg.filterAlpha.toFixed(2);
    document.getElementById('stab').checked = msg.stabilizerEnabled;
  } else if (msg.type === 'log') {
    log(msg.message);
  }
};

function sendSettings() {
  const s = {
    type: 'settings',
    kd: parseFloat(document.getElementById('kd').value),
    filterAlpha: parseFloat(document.getElementById('alpha').value),
    stabilizerEnabled: document.getElementById('stab').checked
  };
  ws.send(JSON.stringify(s));
}

document.getElementById('kd').oninput = e => {
  document.getElementById('kdVal').textContent = parseFloat(e.target.value).toFixed(1);
  sendSettings();
};
document.getElementById('alpha').oninput = e => {
  document.getElementById('alphaVal').textContent = parseFloat(e.target.value).toFixed(2);
  sendSettings();
};
document.getElementById('stab').onchange = sendSettings;
</script>
</body>
</html>
)";

static void handleRoot() {
  server.send_P(200, "text/html", html);
}

static void wsEvent(uint8_t num, WStype_t type, uint8_t* payload, size_t length) {
  if (type == WStype_TEXT) {
    DynamicJsonDocument doc(256);
    deserializeJson(doc, payload);
    if (doc["type"] == "settings") {
      g_settings.kd = doc["kd"];
      g_settings.filterAlpha = doc["filterAlpha"];
      g_settings.stabilizerEnabled = doc["stabilizerEnabled"];
      prefs.begin("hover", false);
      prefs.putFloat("kd", g_settings.kd);
      prefs.putFloat("alpha", g_settings.filterAlpha);
      prefs.putBool("stab", g_settings.stabilizerEnabled);
      prefs.end();
    }
  }
}

void webserverLog(const char* fmt, ...) {
  char buf[128];
  va_list args;
  va_start(args, fmt);
  vsnprintf(buf, sizeof(buf), fmt, args);
  va_end(args);

  taskENTER_CRITICAL(&g_logMux);
  strncpy(g_logBuffer[g_logHead], buf, sizeof(g_logBuffer[0]) - 1);
  g_logBuffer[g_logHead][sizeof(g_logBuffer[0]) - 1] = '\0';
  g_logHead = (g_logHead + 1) % LOG_BUFFER_SIZE;
  if (g_logCount < LOG_BUFFER_SIZE) g_logCount++;
  taskEXIT_CRITICAL(&g_logMux);

  DynamicJsonDocument doc(256);
  doc["type"] = "log";
  doc["message"] = buf;
  String out;
  serializeJson(doc, out);
  ws.broadcastTXT(out);
}

bool webserverInit(const Settings& settings) {
  g_settings = settings;
  prefs.begin("hover", false);
  g_settings.kd = prefs.getFloat("kd", 0.0f);
  g_settings.filterAlpha = prefs.getFloat("alpha", 0.1f);
  g_settings.stabilizerEnabled = prefs.getBool("stab", false);
  prefs.end();

  WiFi.softAP(WIFI_SSID, WIFI_PASS);
  IPAddress IP = WiFi.softAPIP();
  Serial.print("AP IP: ");
  Serial.println(IP);

  server.on("/", handleRoot);
  server.begin();
  ws.begin();
  ws.onEvent(wsEvent);
  webserverLog("Webserver started. AP IP: %s", IP.toString().c_str());
  return true;
}

void webserverLoop() {
  server.handleClient();
  ws.loop();
}

void webserverBroadcastTelemetry(const Telemetry& tel) {
  DynamicJsonDocument doc(512);
  doc["type"] = "telemetry";
  doc["rcValid"] = tel.rcValid;
  doc["imuValid"] = tel.imuValid;
  doc["loopHz"] = tel.loopHz;
  doc["gyroZRaw"] = tel.gyroZRaw;
  doc["gyroZFilt"] = tel.gyroZFilt;
  doc["correction"] = tel.correction;
  doc["pwmLeftUs"] = tel.pwmLeftUs;
  doc["pwmRightUs"] = tel.pwmRightUs;
  doc["loopDtUs"] = tel.loopDtUs;
  String out;
  serializeJson(doc, out);
  ws.broadcastTXT(out);
}

void webserverUpdateSettings(const Settings& settings) {
  g_settings = settings;
  DynamicJsonDocument doc(256);
  doc["type"] = "settings";
  doc["kd"] = g_settings.kd;
  doc["filterAlpha"] = g_settings.filterAlpha;
  doc["stabilizerEnabled"] = g_settings.stabilizerEnabled;
  String out;
  serializeJson(doc, out);
  ws.broadcastTXT(out);
}
