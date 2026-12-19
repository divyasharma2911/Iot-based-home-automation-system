/*
  ESP32 Smart Home
  ----------------
  - 3 lights + 1 fan (4-channel relay)
  - PIR motion security with Telegram alerts
  - Smoke sensor (temporarily disabled)
  - Servo control
  - Web dashboard

  Board: ESP32 Dev Module
  Library: ESP32Servo
*/

#include <WiFi.h>
#include <WebServer.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ESP32Servo.h>

// ================= SETTINGS =================

const char* WIFI_SSID = "";
const char* WIFI_PASSWORD = "";

const String BOT_TOKEN = "";
const String CHAT_ID = "";

#define RELAY_ACTIVE_LOW true

const int SMOKE_THRESHOLD = 500;

// Smoke sensor is not connected yet.
// Change to true ONLY after connecting and testing it.
const bool SMOKE_SENSOR_ENABLED = true;

// Minimum gap between motion alerts
const unsigned long MOTION_COOLDOWN = 15000;

// ============================================

// ---------- Pins ----------

const int PIR_PIN = 13;
const int LED_PIN = 2;
const int SMOKE_PIN = 35;
const int BUZZER_PIN = 25;
const int SERVO_PIN = 18;

const int RELAY_PINS[4] = {23, 22, 21, 19};

#if RELAY_ACTIVE_LOW
  #define RELAY_ON LOW
  #define RELAY_OFF HIGH
#else
  #define RELAY_ON HIGH
  #define RELAY_OFF LOW
#endif

// ---------- State ----------

WebServer server(80);
Servo myServo;

bool relayState[4] = {false, false, false, false};

bool servoOn = false;
bool systemArmed = false;
bool motionDetected = false;
bool smokeAlarm = false;

int smokeValue = 0;

unsigned long lastSmokeRead = 0;
unsigned long lastSmokeAlert = 0;
unsigned long lastMotionAlert = 0;

bool motionAlertSent = false;

// ---------- Web page ----------

const char PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Home control</title>

<style>
  :root {
    --bg: #0e1424;
    --panel: #161e33;
    --line: #26314d;
    --text: #e8eefc;
    --mute: #8c9abb;
    --amber: #ffb84d;
    --teal: #3ddbc0;
    --red: #ff5d6c;
  }

  * {
    box-sizing: border-box;
    -webkit-tap-highlight-color: transparent;
  }

  body {
    margin: 0;
    padding: 20px 16px 48px;
    min-height: 100vh;
    background:
      radial-gradient(900px 500px at 15% -10%, #22305c 0, transparent 60%),
      radial-gradient(700px 420px at 100% 10%, #2b1f4f 0, transparent 55%),
      var(--bg);
    color: var(--text);
    font-family: "Segoe UI", system-ui, -apple-system, Roboto, Arial, sans-serif;
  }

  .wrap {
    max-width: 720px;
    margin: 0 auto;
  }

  header {
    display: flex;
    justify-content: space-between;
    align-items: flex-end;
    margin-bottom: 18px;
  }

  h1 {
    margin: 0;
    font-size: 30px;
    font-weight: 700;
    letter-spacing: -0.5px;
  }

  .sub {
    margin: 4px 0 0;
    color: var(--mute);
    font-size: 14px;
  }

  .conn {
    display: flex;
    align-items: center;
    gap: 8px;
    font-size: 13px;
    color: var(--mute);
  }

  .dot {
    width: 10px;
    height: 10px;
    border-radius: 50%;
    background: var(--red);
  }

  .dot.ok {
    background: var(--teal);
    box-shadow: 0 0 10px var(--teal);
  }

  h2 {
    margin: 26px 0 12px;
    font-size: 17px;
    font-weight: 600;
    color: var(--mute);
  }

  #banner {
    display: none;
    margin-bottom: 14px;
    padding: 14px 16px;
    border-radius: 14px;
    background: rgba(255, 93, 108, 0.15);
    border: 1px solid var(--red);
    color: #ffd3d7;
    font-weight: 600;
    animation: pulse 1s infinite;
  }

  @keyframes pulse {
    50% {
      background: rgba(255, 93, 108, 0.3);
    }
  }

  .tiles {
    display: grid;
    grid-template-columns: repeat(2, 1fr);
    gap: 12px;
  }

  .tile {
    position: relative;
    text-align: left;
    cursor: pointer;
    font: inherit;
    color: inherit;
    padding: 18px 16px;
    border-radius: 20px;
    min-height: 130px;
    background: var(--panel);
    border: 1px solid var(--line);
    transition:
      background .25s,
      border-color .25s,
      box-shadow .25s,
      transform .1s;
  }

  .tile:active {
    transform: scale(0.97);
  }

  .tile:focus-visible,
  .btn:focus-visible {
    outline: 3px solid var(--teal);
    outline-offset: 2px;
  }

  .tile .icon {
    font-size: 34px;
    display: block;
    filter: grayscale(1) opacity(.55);
    transition: filter .25s;
  }

  .tile .name {
    display: block;
    margin-top: 14px;
    font-size: 18px;
    font-weight: 600;
  }

  .tile .state {
    display: block;
    margin-top: 2px;
    font-size: 14px;
    color: var(--mute);
  }

  .tile.on.light {
    background: linear-gradient(160deg, #3a2c12, #1d1a22);
    border-color: var(--amber);
    box-shadow: 0 0 28px rgba(255, 184, 77, 0.35);
  }

  .tile.on.light .icon {
    filter: none;
  }

  .tile.on.light .state {
    color: var(--amber);
  }

  .tile.on.fan {
    background: linear-gradient(160deg, #0f3a3a, #151e30);
    border-color: var(--teal);
    box-shadow: 0 0 28px rgba(61, 219, 192, 0.3);
  }

  .tile.on.fan .icon {
    filter: none;
    animation: spin 1s linear infinite;
    display: inline-block;
  }

  .tile.on.fan .state {
    color: var(--teal);
  }

  @keyframes spin {
    to {
      transform: rotate(360deg);
    }
  }

  .panel {
    background: var(--panel);
    border: 1px solid var(--line);
    border-radius: 20px;
    padding: 18px;
  }

  .row {
    display: flex;
    justify-content: space-between;
    align-items: center;
    gap: 12px;
  }

  .row + .row {
    margin-top: 14px;
  }

  .label {
    font-size: 16px;
    font-weight: 600;
  }

  .hint {
    font-size: 13px;
    color: var(--mute);
    margin-top: 2px;
  }

  .pill {
    padding: 5px 14px;
    border-radius: 20px;
    font-size: 13px;
    font-weight: 600;
    white-space: nowrap;
    background: #26314d;
    color: var(--mute);
  }

  .pill.good {
    background: rgba(61, 219, 192, 0.16);
    color: var(--teal);
  }

  .pill.bad {
    background: rgba(255, 93, 108, 0.18);
    color: var(--red);
  }

  .btn {
    border: 0;
    cursor: pointer;
    font: inherit;
    font-weight: 600;
    font-size: 16px;
    padding: 13px 22px;
    border-radius: 14px;
    color: #08111f;
    background: var(--teal);
    transition: background .25s, transform .1s;
  }

  .btn:active {
    transform: scale(0.96);
  }

  .btn.arm {
    background: var(--red);
    color: #fff;
  }

  .big {
    font-size: 40px;
    font-weight: 700;
    letter-spacing: -1px;
  }

  .meter {
    position: relative;
    height: 14px;
    background: #0e1424;
    border-radius: 10px;
    margin: 12px 0 8px;
    border: 1px solid var(--line);
  }

  #fill {
    height: 100%;
    width: 0;
    border-radius: 10px;
    background: var(--teal);
    transition: width .5s, background .5s;
  }

  #limit {
    position: absolute;
    top: -5px;
    width: 2px;
    height: 22px;
    background: var(--amber);
  }

  .scale {
    display: flex;
    justify-content: space-between;
    font-size: 12px;
    color: var(--mute);
  }

  .dial {
    width: 64px;
    height: 64px;
    border-radius: 50%;
    border: 2px solid var(--line);
    position: relative;
    flex-shrink: 0;
    background: #0e1424;
  }

  .arm-line {
    position: absolute;
    left: 50%;
    top: 50%;
    width: 26px;
    height: 4px;
    margin-top: -2px;
    background: var(--amber);
    border-radius: 4px;
    transform-origin: 0 50%;
    transform: rotate(0deg);
    transition: transform .6s;
  }

  .arm-hub {
    position: absolute;
    left: 50%;
    top: 50%;
    width: 12px;
    height: 12px;
    margin: -6px 0 0 -6px;
    border-radius: 50%;
    background: var(--text);
  }

  footer {
    margin-top: 28px;
    text-align: center;
    font-size: 12px;
    color: var(--mute);
  }

  @media (prefers-reduced-motion: reduce) {
    * {
      animation: none !important;
      transition: none !important;
    }
  }
</style>
</head>

<body>
<div class="wrap">

  <header>
    <div>
      <h1>Home control</h1>
      <p class="sub">Lights, fan, security and safety</p>
    </div>
    <div class="conn">
      <span class="dot" id="dot"></span>
      <span id="connText">Connecting</span>
    </div>
  </header>

  <div id="banner"></div>

  <h2>Lights and fan</h2>

  <div class="tiles">
    <button class="tile light" id="t0" onclick="toggleRelay(0)">
      <span class="icon">💡</span>
      <span class="name">Light 1</span>
      <span class="state">Off</span>
    </button>

    <button class="tile light" id="t1" onclick="toggleRelay(1)">
      <span class="icon">💡</span>
      <span class="name">Light 2</span>
      <span class="state">Off</span>
    </button>

    <button class="tile light" id="t2" onclick="toggleRelay(2)">
      <span class="icon">💡</span>
      <span class="name">Light 3</span>
      <span class="state">Off</span>
    </button>

    <button class="tile fan" id="t3" onclick="toggleRelay(3)">
      <span class="icon">🌀</span>
      <span class="name">Fan</span>
      <span class="state">Off</span>
    </button>
  </div>

  <h2>Security</h2>

  <div class="panel">
    <div class="row">
      <div>
        <div class="label">Away mode</div>
        <div class="hint" id="armHint">Motion alerts are off</div>
      </div>
      <button class="btn" id="armBtn" onclick="toggleArm()">Turn on</button>
    </div>

    <div class="row">
      <div class="label">Motion sensor</div>
      <span class="pill" id="motionPill">Not watching</span>
    </div>
  </div>

  <h2>Smoke sensor</h2>

  <div class="panel">
    <div class="row">
      <div class="big" id="smokeVal">0</div>
      <span class="pill" id="smokePill">Sensor disconnected</span>
    </div>

    <div class="meter">
      <div id="fill"></div>
      <div id="limit"></div>
    </div>

    <div class="scale">
      <span>Clean air</span>
      <span>Alarm level</span>
      <span>Max</span>
    </div>
  </div>

  <h2>Servo</h2>

  <div class="panel">
    <div class="row">
      <div class="dial">
        <div class="arm-line" id="armLine"></div>
        <div class="arm-hub"></div>
      </div>

      <div style="flex:1">
        <div class="label">Servo position</div>
        <div class="hint" id="servoHint">At 0°</div>
      </div>

      <button class="btn" id="servoBtn" onclick="toggleServo()">
        Move to 90°
      </button>
    </div>
  </div>

  <footer id="footer">Updates every 2 seconds</footer>

</div>

<script>
var S = null;

function $(id) {
  return document.getElementById(id);
}

function call(path) {
  fetch(path)
    .then(function(r) { return r.json(); })
    .then(render)
    .catch(offline);
}

function toggleRelay(i) {
  if (S) {
    call('/relay?id=' + i + '&state=' + (S.relays[i] ? 'off' : 'on'));
  }
}

function toggleServo() {
  if (S) {
    call('/servo?state=' + (S.servo ? 'off' : 'on'));
  }
}

function toggleArm() {
  if (S) {
    call('/arm?state=' + (S.armed ? 'off' : 'on'));
  }
}

function offline() {
  $('dot').className = 'dot';
  $('connText').textContent = 'Not connected';
}

function setPill(id, text, cls) {
  var el = $(id);
  el.textContent = text;
  el.className = 'pill ' + cls;
}

function render(s) {
  S = s;

  $('dot').className = 'dot ok';
  $('connText').textContent = 'Connected';

  for (var i = 0; i < 4; i++) {
    var t = $('t' + i);
    t.classList.toggle('on', s.relays[i]);
    t.querySelector('.state').textContent =
      s.relays[i] ? 'On' : 'Off';
  }

  $('armBtn').textContent = s.armed ? 'Turn off' : 'Turn on';
  $('armBtn').className = s.armed ? 'btn' : 'btn arm';

  $('armHint').textContent = s.armed
    ? 'Watching for motion'
    : 'Motion alerts are off';

  if (!s.armed) {
    setPill('motionPill', 'Not watching', '');
  } else if (s.motion) {
    setPill('motionPill', 'Motion detected', 'bad');
  } else {
    setPill('motionPill', 'All quiet', 'good');
  }

  $('smokeVal').textContent = s.smoke;

  $('fill').style.width =
    Math.min(100, s.smoke / 4095 * 100) + '%';

  $('fill').style.background =
    s.smokeAlarm ? 'var(--red)' : 'var(--teal)';

  $('limit').style.left =
    (s.limit / 4095 * 100) + '%';

  if (!s.smokeEnabled) {
    setPill('smokePill', 'Sensor disconnected', '');
  } else if (s.smokeAlarm) {
    setPill('smokePill', 'Smoke detected', 'bad');
  } else {
    setPill('smokePill', 'Air is clear', 'good');
  }

  $('armLine').style.transform =
    'rotate(' + (s.servo ? 180 : 0) + 'deg)';

  $('servoHint').textContent =
    s.servo ? 'At 180°' : 'At 0°';

  $('servoBtn').textContent =
    s.servo ? 'Move to 0°' : 'Move to 180°';

  var b = $('banner');

  if (s.smokeEnabled && s.smokeAlarm) {
    b.textContent = 'Smoke detected. Check your home now.';
    b.style.display = 'block';
  } else if (s.armed && s.motion) {
    b.textContent = 'Motion detected while away mode is on.';
    b.style.display = 'block';
  } else {
    b.style.display = 'none';
  }

  $('footer').textContent =
    'Wi-Fi signal ' + s.rssi +
    ' dBm. Updates every 2 seconds.';
}

function refresh() {
  fetch('/status')
    .then(function(r) { return r.json(); })
    .then(render)
    .catch(offline);
}

refresh();
setInterval(refresh, 2000);
</script>

</body>
</html>
)rawliteral";

// ---------- Telegram ----------

String urlEncode(const String& text) {
  String out = "";
  char buf[4];

  for (size_t i = 0; i < text.length(); i++) {
    char c = text[i];

    if (isalnum((unsigned char)c) ||
        c == '-' || c == '_' || c == '.' || c == '~') {
      out += c;
    } else {
      sprintf(buf, "%%%02X", (unsigned char)c);
      out += buf;
    }
  }

  return out;
}

void sendTelegram(const String& message) {
  if (WiFi.status() != WL_CONNECTED) return;

  WiFiClientSecure client;
  client.setInsecure();  // Prototype only; skips certificate validation

  HTTPClient http;

  String url = "https://api.telegram.org/bot" + BOT_TOKEN +
               "/sendMessage?chat_id=" + CHAT_ID +
               "&text=" + urlEncode(message);

  if (http.begin(client, url)) {
    int code = http.GET();

    if (code >= 200 && code < 300) {
      Serial.println("Telegram message sent");
    } else {
      Serial.print("Telegram HTTP result: ");
      Serial.println(code);
    }

    http.end();
  }
}

// ---------- Helpers ----------

void applyRelay(int index, bool on) {
  relayState[index] = on;
  digitalWrite(RELAY_PINS[index], on ? RELAY_ON : RELAY_OFF);
}

void sendStatus() {
  String json = "{\"relays\":[";

  for (int i = 0; i < 4; i++) {
    json += relayState[i] ? "true" : "false";
    if (i < 3) json += ",";
  }

  json += "],";

  json += "\"servo\":";
  json += servoOn ? "true" : "false";

  json += ",\"armed\":";
  json += systemArmed ? "true" : "false";

  json += ",\"motion\":";
  json += motionDetected ? "true" : "false";

  json += ",\"smoke\":";
  json += String(smokeValue);

  json += ",\"limit\":";
  json += String(SMOKE_THRESHOLD);

  json += ",\"smokeAlarm\":";
  json += smokeAlarm ? "true" : "false";

  json += ",\"smokeEnabled\":";
  json += SMOKE_SENSOR_ENABLED ? "true" : "false";

  json += ",\"rssi\":";
  json += String(WiFi.RSSI());

  json += "}";

  server.send(200, "application/json", json);
}

bool isOnOff(const String& state) {
  return state == "on" || state == "off";
}

// ---------- Route handlers ----------

void handleRoot() {
  server.send_P(200, "text/html; charset=utf-8", PAGE);
}

void handleStatus() {
  sendStatus();
}

void handleRelay() {
  int id = server.arg("id").toInt();
  String state = server.arg("state");

  if (id < 0 || id > 3 || !isOnOff(state)) {
    server.send(400, "text/plain", "Bad request");
    return;
  }

  applyRelay(id, state == "on");
  sendStatus();
}

void handleServo() {
  String state = server.arg("state");

  if (!isOnOff(state)) {
    server.send(400, "text/plain", "Bad request");
    return;
  }

  servoOn = (state == "on");
  myServo.write(servoOn ? 90 : 0);
  sendStatus();
}

void handleArm() {
  String state = server.arg("state");

  if (!isOnOff(state)) {
    server.send(400, "text/plain", "Bad request");
    return;
  }

  bool wasArmed = systemArmed;

  systemArmed = (state == "on");
  motionDetected = false;

  // A new Away Mode session allows a fresh alert.
  if (systemArmed && !wasArmed) {
    motionAlertSent = false;
    lastMotionAlert = 0;
  }

  digitalWrite(LED_PIN, systemArmed ? HIGH : LOW);

  sendStatus();

  if (systemArmed && !wasArmed) {
    sendTelegram("Security system ARMED. Away mode is on.");
  } else if (!systemArmed && wasArmed) {
    sendTelegram("Security system DISARMED. Welcome home.");
  }
}

void handleNotFound() {
  server.send(404, "text/plain", "Not found");
}

// ---------- Smoke sensor ----------

void checkSmoke() {
  if (!SMOKE_SENSOR_ENABLED) {
    smokeAlarm = false;
    smokeValue = 0;
    digitalWrite(BUZZER_PIN, LOW);
    return;
  }

  if (millis() - lastSmokeRead < 500) return;
  lastSmokeRead = millis();

  long total = 0;

  for (int i = 0; i < 10; i++) {
    total += analogRead(SMOKE_PIN);
  }

  smokeValue = (int)(total / 10);
  Serial.print("Smoke GPIO: ");
  Serial.println(SMOKE_PIN);

  Serial.print("Raw Smoke reading: ");
  Serial.println(analogRead(SMOKE_PIN));

  Serial.print("Average smoke reading: ");
  Serial.println(smokeValue);

  if (!smokeAlarm && smokeValue > SMOKE_THRESHOLD) {
    smokeAlarm = true;
    digitalWrite(BUZZER_PIN, HIGH);

    if (lastSmokeAlert == 0 ||
        millis() - lastSmokeAlert > 30000) {

      lastSmokeAlert = millis();
      sendTelegram("FIRE ALERT! Smoke detected at home!");
    }
  }
  else if (smokeAlarm &&
           smokeValue < SMOKE_THRESHOLD - 200) {

    smokeAlarm = false;
    digitalWrite(BUZZER_PIN, LOW);
  }
}

// ---------- Motion sensor ----------


void checkMotion() {
  static bool wasArmed = false;
  static bool previousPirState = false;
  static unsigned long lastAlert = 0;
  static bool firstAlert = true;

  // Security OFF
  if (!systemArmed) {
    motionDetected = false;
    wasArmed = false;
    previousPirState = false;
    firstAlert = true;
    return;
  }

  bool pirHigh = (digitalRead(PIR_PIN) == HIGH);
  motionDetected = pirHigh;
  Serial.print("PIR: ");
  Serial.println(pirHigh);
  // Initialize when Away Mode is activated
  if (!wasArmed) {
    wasArmed = true;
    previousPirState = pirHigh;
    Serial.println("Security monitoring started");
    return;
  }

  // Detect new movement
  if (pirHigh && !previousPirState) {
    Serial.println("New PIR motion detected");

    if (firstAlert || millis() - lastAlert >= 5000) {
      firstAlert = false;
      lastAlert = millis();

      Serial.println("SENDING TELEGRAM ALERT");

      sendTelegram(
        "SECURITY ALERT! Intrusion detected at home!"
      );
    } else {
      Serial.println("Motion ignored: 5-second cooldown");
    }
  }

  previousPirState = pirHigh;
}

// ---------- Setup ----------

void setup() {
  Serial.begin(115200);

  pinMode(PIR_PIN, INPUT);
  pinMode(SMOKE_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  digitalWrite(LED_PIN, LOW);
  digitalWrite(BUZZER_PIN, LOW);

  smokeAlarm = false;
  smokeValue = 0;

  // Relays start OFF
  for (int i = 0; i < 4; i++) {
    pinMode(RELAY_PINS[i], OUTPUT);
    digitalWrite(RELAY_PINS[i], RELAY_OFF);
  }

  myServo.attach(SERVO_PIN);
  myServo.write(0);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.print("Connecting to Wi-Fi");

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.println("Connected!");

  Serial.print("Open in browser: http://");
  Serial.println(WiFi.localIP());

  server.on("/", handleRoot);
  server.on("/status", handleStatus);
  server.on("/relay", handleRelay);
  server.on("/servo", handleServo);
  server.on("/arm", handleArm);

  server.onNotFound(handleNotFound);
  server.begin();

  Serial.println("HTTP server started");
}

// ---------- Loop ----------

void loop() {
  server.handleClient();

  checkSmoke();
  checkMotion();

  // Reconnect if Wi-Fi drops
  if (WiFi.status() != WL_CONNECTED) {
    WiFi.reconnect();
    delay(2000);
  }
}