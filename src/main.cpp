#include <Arduino.h>
#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <Preferences.h>
#include <DNSServer.h>

Preferences preferences;
DNSServer dnsServer;

struct MotorConfig
{
  int forward_m1 = 200;
  int forward_m2 = 200;
  int backward_m1 = -200;
  int backward_m2 = -200;
  int left_m1 = -150;
  int left_m2 = 150;
  int right_m1 = 150;
  int right_m2 = -150;
  int forward_left_m1 = 100;
  int forward_left_m2 = 200;
  int forward_right_m1 = 200;
  int forward_right_m2 = 100;
  int backward_left_m1 = -100;
  int backward_left_m2 = -200;
  int backward_right_m1 = -200;
  int backward_right_m2 = -100;
} config;

const char *ssid = "supercar";
const char *password = "CarCar123";

AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE HTML>
<html>
<head>
  <title>ESP32 Car Control</title>
  <meta name="viewport" content="width=device-width, initial-scale=1, maximum-scale=1, user-scalable=no, viewport-fit=cover">
  <style>
    body {
      font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, Helvetica, Arial, sans-serif;
      background-color: #2c3e50;
      color: white;
      display: flex;
      flex-direction: column;
      align-items: center;
      justify-content: center;
      height: 100vh;
      margin: 0;
      padding: env(safe-area-inset-top) env(safe-area-inset-right) env(safe-area-inset-bottom) env(safe-area-inset-left);
      box-sizing: border-box;
      touch-action: none;
      position: relative;
      user-select: none;
      -webkit-user-select: none;
    }
    h1 { margin-bottom: 20px; font-size: 1.5rem; }
    .control-grid {
      display: grid;
      grid-template-columns: repeat(3, 1fr);
      gap: 15px;
      background: rgba(52, 73, 94, 0.8);
      backdrop-filter: blur(10px);
      -webkit-backdrop-filter: blur(10px);
      padding: 25px;
      border-radius: 30px;
      box-shadow: 0 8px 32px rgba(0,0,0,0.3);
    }
    .button {
      width: 80px;
      height: 80px;
      border: none;
      border-radius: 20px;
      background-color: #ecf0f1;
      color: #2c3e50;
      font-size: 32px;
      font-weight: bold;
      cursor: pointer;
      display: flex;
      align-items: center;
      justify-content: center;
      transition: transform 0.1s, background-color 0.1s;
      user-select: none;
      -webkit-user-select: none;
      -webkit-tap-highlight-color: transparent;
      -webkit-touch-callout: none;
      touch-action: none;
      box-shadow: 0 4px 6px rgba(0,0,0,0.1);
    }
    .button:active, .button.active {
      transform: scale(0.92);
      background-color: #bdc3c7;
    }
    .button.stop {
      background-color: #e74c3c;
      color: white;
      font-size: 18px;
    }
    .button.stop:active {
      background-color: #c0392b;
    }
    .release-btn {
      margin-top: 20px;
      width: 200px;
      height: 50px;
      background-color: #f39c12;
      color: white;
      font-size: 18px;
      border-radius: 25px;
      border: none;
      font-weight: bold;
      box-shadow: 0 4px 6px rgba(0,0,0,0.2);
    }
    .config-btn {
      position: absolute;
      top: calc(20px + env(safe-area-inset-top));
      right: calc(20px + env(safe-area-inset-right));
      background: rgba(255, 255, 255, 0.15);
      backdrop-filter: blur(5px);
      -webkit-backdrop-filter: blur(5px);
      border: none;
      border-radius: 50%;
      width: 48px;
      height: 48px;
      display: flex;
      align-items: center;
      justify-content: center;
      color: #ecf0f1;
      cursor: pointer;
      text-decoration: none;
      transition: background 0.2s;
      z-index: 100;
    }
    .config-btn:active {
      background: rgba(255, 255, 255, 0.3);
    }
    .config-btn svg {
      width: 24px;
      height: 24px;
      fill: currentColor;
    }
    .status-indicator {
      position: absolute;
      top: calc(20px + env(safe-area-inset-top));
      left: calc(20px + env(safe-area-inset-left));
      width: 12px;
      height: 12px;
      border-radius: 50%;
      background-color: #e74c3c;
      box-shadow: 0 0 10px rgba(231, 76, 60, 0.5);
      transition: background-color 0.3s, box-shadow 0.3s;
      z-index: 100;
    }
    .status-indicator.connected {
      background-color: #2ecc71;
      box-shadow: 0 0 10px rgba(46, 204, 113, 0.5);
    }
  </style>
</head>
<body>
  <div id="ws-status" class="status-indicator" title="WebSocket Status"></div>
  <a href="/config" class="config-btn" aria-label="Configuration">
    <svg viewBox="0 0 24 24">
      <path d="M19.14,12.94c0.04-0.3,0.06-0.61,0.06-0.94c0-0.32-0.02-0.64-0.06-0.94l2.03-1.58c0.18-0.14,0.23-0.41,0.12-0.61 l-1.92-3.32c-0.12-0.22-0.37-0.29-0.59-0.22l-2.39,0.96c-0.5-0.38-1.03-0.7-1.62-0.94L14.4,2.81c-0.04-0.24-0.24-0.41-0.48-0.41 h-3.84c-0.24,0-0.43,0.17-0.47,0.41L9.25,5.35C8.66,5.59,8.12,5.92,7.63,6.29L5.24,5.33c-0.22-0.08-0.47,0-0.59,0.22L2.74,8.87 C2.62,9.08,2.66,9.34,2.86,9.48l2.03,1.58C4.84,11.36,4.8,11.69,4.8,12s0.02,0.64,0.06,0.94l-2.03,1.58 c-0.18,0.14-0.23,0.41-0.12,0.61l1.92,3.32c0.12,0.22,0.37,0.29,0.59,0.22l2.39-0.96c0.5,0.38,1.03,0.7,1.62,0.94l0.36,2.54 c0.05,0.24,0.24,0.41,0.48,0.41h3.84c0.24,0,0.44-0.17,0.47-0.41l0.36-2.54c0.59-0.24,1.13-0.56,1.62-0.94l2.39,0.96 c0.22,0.08,0.47,0,0.59-0.22l1.92-3.32c0.12-0.22,0.07-0.47-0.12-0.61L19.14,12.94z M12,15.6c-1.98,0-3.6-1.62-3.6-3.6 s1.62-3.6,3.6-3.6s3.6,1.62,3.6,3.6S13.98,15.6,12,15.6z"/>
    </svg>
  </a>

  <h1>ESP32 Car Control</h1>
  <div class="control-grid">
    <button class="button" onmousedown="send('forward-left')" onmouseup="send('stop')" ontouchstart="send('forward-left')" ontouchend="send('stop')">&#8598;</button>
    <button class="button" onmousedown="send('forward')" onmouseup="send('stop')" ontouchstart="send('forward')" ontouchend="send('stop')">&#8593;</button>
    <button class="button" onmousedown="send('forward-right')" onmouseup="send('stop')" ontouchstart="send('forward-right')" ontouchend="send('stop')">&#8599;</button>
    
    <button class="button" onmousedown="send('left')" onmouseup="send('stop')" ontouchstart="send('left')" ontouchend="send('stop')">&#8592;</button>
    <button class="button stop" onmousedown="send('force_stop')" onmouseup="send('stop')" ontouchstart="send('force_stop')" ontouchend="send('stop')">STOP</button>
    <button class="button" onmousedown="send('right')" onmouseup="send('stop')" ontouchstart="send('right')" ontouchend="send('stop')">&#8594;</button>
    
    <button class="button" onmousedown="send('backward-left')" onmouseup="send('stop')" ontouchstart="send('backward-left')" ontouchend="send('stop')">&#8601;</button>
    <button class="button" onmousedown="send('backward')" onmouseup="send('stop')" ontouchstart="send('backward')" ontouchend="send('stop')">&#8595;</button>
    <button class="button" onmousedown="send('backward-right')" onmouseup="send('stop')" ontouchstart="send('backward-right')" ontouchend="send('stop')">&#8600;</button>
  </div>
  
  <button class="button release-btn" onmousedown="send('release')" ontouchstart="send('release')">RELEASE MOTORS</button>

<script>
  // Prevent default touch behavior to avoid scrolling while driving
  document.addEventListener('touchmove', function(e) { e.preventDefault(); }, { passive: false });
  // Prevent double tap zoom
  document.addEventListener('dblclick', function(e) { e.preventDefault(); }, { passive: false });
  // Prevent pinch zoom
  document.addEventListener('gesturestart', function(e) { e.preventDefault(); });

  var gateway = `ws://${window.location.hostname}/ws`;
  var websocket;
  var heartbeatInterval;
  
  function initWebSocket() {
    console.log('Trying to open a WebSocket connection...');
    websocket = new WebSocket(gateway);
    websocket.onopen    = onOpen;
    websocket.onclose   = onClose;
    websocket.onmessage = onMessage;
  }
  
  function onOpen(event) {
    console.log('Connection opened');
    document.getElementById('ws-status').classList.add('connected');
    // Start sending heartbeat every 200ms
    heartbeatInterval = setInterval(function() {
      if (websocket && websocket.readyState === WebSocket.OPEN) {
        websocket.send('heartbeat');
      }
    }, 200);
  }
  
  function onClose(event) {
    console.log('Connection closed');
    document.getElementById('ws-status').classList.remove('connected');
    // Stop heartbeat on disconnect
    if (heartbeatInterval) {
      clearInterval(heartbeatInterval);
    }
    setTimeout(initWebSocket, 2000);
  }
  
  function onMessage(event) {
    console.log(event.data);
  }
  
  function send(action) {
    if (websocket && websocket.readyState === WebSocket.OPEN) {
      websocket.send(action);
    }
  }
  
  window.addEventListener('load', onLoad);
  function onLoad(event) {
    initWebSocket();
  }

  document.addEventListener('visibilitychange', function() {
    if (document.hidden) {
      send('force_stop');
    }
  });
</script>
</body>
</html>
)rawliteral";

/*
 * Dual H-Bridge Motor Driver Module Test Program
 */

// --- Pin Definitions ---

// Motor 1 (M1) control pins
#define M1_PWM_PIN 6  // (to CN1 Pin 2) Must be a PWM pin
#define M1_INA_PIN 3  // (to CN1 Pin 3)
#define M1_INB_PIN 10 // (to CN1 Pin 10)

// Motor 2 (M2) control pins
#define M2_PWM_PIN 2 // (to CN1 Pin 6) Must be a PWM pin
#define M2_INA_PIN 7 // (to CN1 Pin 7)
#define M2_INB_PIN 5 // (to CN1 Pin 11)

// --- Motor 1 Control Functions ---

// Set M1 speed (0-255)
void setMotor1Speed(int speed)
{
  // Constrain speed between 0-255
  speed = constrain(speed, 0, 255);
  analogWrite(M1_PWM_PIN, speed);
}

// M1 Forward (INA=L, INB=H)
void forwardMotor1()
{
  digitalWrite(M1_INA_PIN, LOW);
  digitalWrite(M1_INB_PIN, HIGH);
}

// M1 Reverse (INA=H, INB=L)
void reverseMotor1()
{
  digitalWrite(M1_INA_PIN, HIGH);
  digitalWrite(M1_INB_PIN, LOW);
}

// M1 Brake (INA=L, INB=L)
void brakeMotor1()
{
  digitalWrite(M1_INA_PIN, LOW);
  digitalWrite(M1_INB_PIN, LOW);
  setMotor1Speed(0); // Although the logic table says PWM is X (don't care), setting to 0 is safer
}

// M1 Coast (INA=H, INB=H)
void coastMotor1()
{
  digitalWrite(M1_INA_PIN, HIGH);
  digitalWrite(M1_INB_PIN, HIGH);
  setMotor1Speed(0);
}

// --- Motor 2 Control Functions ---

// Set M2 speed (0-255)
void setMotor2Speed(int speed)
{
  speed = constrain(speed, 0, 255);
  analogWrite(M2_PWM_PIN, speed);
}

// M2 Forward (INA=L, INB=H)
void forwardMotor2()
{
  digitalWrite(M2_INA_PIN, LOW);
  digitalWrite(M2_INB_PIN, HIGH);
}

// M2 Reverse (INA=H, INB=L)
void reverseMotor2()
{
  digitalWrite(M2_INA_PIN, HIGH);
  digitalWrite(M2_INB_PIN, LOW);
}

// M2 Brake (INA=L, INB=L)
void brakeMotor2()
{
  digitalWrite(M2_INA_PIN, LOW);
  digitalWrite(M2_INB_PIN, LOW);
  setMotor2Speed(0);
}

// M2 Coast (INA=H, INB=H)
void coastMotor2()
{
  digitalWrite(M2_INA_PIN, HIGH);
  digitalWrite(M2_INB_PIN, HIGH);
  setMotor2Speed(0);
}

// --- Soft Start/Stop Variables ---
volatile int targetVelocityM1 = 0;
volatile int currentVelocityM1 = 0;
volatile int targetVelocityM2 = 0;
volatile int currentVelocityM2 = 0;
volatile bool isCoasting = false;
unsigned long lastSpeedUpdate = 0;
const int speedStep = 5;
const int speedInterval = 10;

// --- Heartbeat Timeout Variables ---
volatile unsigned long lastHeartbeat = 0;
const unsigned long HEARTBEAT_TIMEOUT = 500; // 1500ms timeout

void handleWebSocketMessage(void *arg, uint8_t *data, size_t len)
{
  AwsFrameInfo *info = (AwsFrameInfo *)arg;
  if (info->final && info->index == 0 && info->len == len && info->opcode == WS_TEXT)
  {
    lastHeartbeat = millis();
    Serial.println(millis() - lastHeartbeat);
    data[len] = 0;
    String message = (char *)data;
    Serial.println(message);
    if (message == "forward")
    {
      targetVelocityM1 = config.forward_m1;
      targetVelocityM2 = config.forward_m2;
      isCoasting = false;
    }
    else if (message == "backward")
    {
      targetVelocityM1 = config.backward_m1;
      targetVelocityM2 = config.backward_m2;
      isCoasting = false;
    }
    else if (message == "left")
    {
      targetVelocityM1 = config.left_m1;
      targetVelocityM2 = config.left_m2;
      isCoasting = false;
    }
    else if (message == "right")
    {
      targetVelocityM1 = config.right_m1;
      targetVelocityM2 = config.right_m2;
      isCoasting = false;
    }
    else if (message == "forward-left")
    {
      targetVelocityM1 = config.forward_left_m1;
      targetVelocityM2 = config.forward_left_m2;
      isCoasting = false;
    }
    else if (message == "forward-right")
    {
      targetVelocityM1 = config.forward_right_m1;
      targetVelocityM2 = config.forward_right_m2;
      isCoasting = false;
    }
    else if (message == "backward-left")
    {
      targetVelocityM1 = config.backward_left_m1;
      targetVelocityM2 = config.backward_left_m2;
      isCoasting = false;
    }
    else if (message == "backward-right")
    {
      targetVelocityM1 = config.backward_right_m1;
      targetVelocityM2 = config.backward_right_m2;
      isCoasting = false;
    }
    else if (message == "stop")
    {
      targetVelocityM1 = 0;
      targetVelocityM2 = 0;
      isCoasting = false;
    }
    else if (message == "force_stop")
    {
      targetVelocityM1 = 0;
      targetVelocityM2 = 0;
      currentVelocityM1 = 0;
      currentVelocityM2 = 0;
      isCoasting = false;
      brakeMotor1();
      brakeMotor2();
    }
    else if (message == "release")
    {
      targetVelocityM1 = 0;
      targetVelocityM2 = 0;
      isCoasting = true;
    }
    // Heartbeat is handled at the beginning of the function
  }
}

void onEvent(AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type,
             void *arg, uint8_t *data, size_t len)
{
  switch (type)
  {
  case WS_EVT_CONNECT:
    Serial.printf("WebSocket client #%u connected from %s\n", client->id(), client->remoteIP().toString().c_str());
    break;
  case WS_EVT_DISCONNECT:
    Serial.printf("WebSocket client #%u disconnected\n", client->id());
    brakeMotor1();
    brakeMotor2();
    break;
  case WS_EVT_DATA:
    handleWebSocketMessage(arg, data, len);
    break;
  case WS_EVT_PONG:
  case WS_EVT_ERROR:
    break;
  }
}

// --- Setup: Initialization ---
void setup()
{
  Serial.begin(250000);

  pinMode(M1_PWM_PIN, OUTPUT);
  pinMode(M1_INA_PIN, OUTPUT);
  pinMode(M1_INB_PIN, OUTPUT);
  pinMode(M2_PWM_PIN, OUTPUT);
  pinMode(M2_INA_PIN, OUTPUT);
  pinMode(M2_INB_PIN, OUTPUT);

  brakeMotor1();
  brakeMotor2();

  // Initialize heartbeat timestamp
  lastHeartbeat = millis();

  preferences.begin("car-config", false);
  config.forward_m1 = preferences.getInt("f_m1", 200);
  config.forward_m2 = preferences.getInt("f_m2", 200);
  config.backward_m1 = preferences.getInt("b_m1", -200);
  config.backward_m2 = preferences.getInt("b_m2", -200);
  config.left_m1 = preferences.getInt("l_m1", -150);
  config.left_m2 = preferences.getInt("l_m2", 150);
  config.right_m1 = preferences.getInt("r_m1", 150);
  config.right_m2 = preferences.getInt("r_m2", -150);
  config.forward_left_m1 = preferences.getInt("fl_m1", 100);
  config.forward_left_m2 = preferences.getInt("fl_m2", 200);
  config.forward_right_m1 = preferences.getInt("fr_m1", 200);
  config.forward_right_m2 = preferences.getInt("fr_m2", 100);
  config.backward_left_m1 = preferences.getInt("bl_m1", -100);
  config.backward_left_m2 = preferences.getInt("bl_m2", -200);
  config.backward_right_m1 = preferences.getInt("br_m1", -200);
  config.backward_right_m2 = preferences.getInt("br_m2", -100);

  WiFi.softAP(ssid, password);
  Serial.print("AP IP address: ");
  Serial.println(WiFi.softAPIP());

  dnsServer.start(53, "*", WiFi.softAPIP());

  ws.onEvent(onEvent);
  server.addHandler(&ws);

  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request)
            { request->send_P(200, "text/html", index_html); });

  server.onNotFound([](AsyncWebServerRequest *request) {
    request->redirect("http://" + WiFi.softAPIP().toString() + "/");
  });

  server.on("/config", HTTP_GET, [](AsyncWebServerRequest *request)
            {
    String html = "<!DOCTYPE HTML><html><head><title>Car Config</title><meta name=\"viewport\" content=\"width=device-width, initial-scale=1, maximum-scale=1, user-scalable=no, viewport-fit=cover\">";
    html += "<style>body{font-family:-apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, Helvetica, Arial, sans-serif;background-color:#2c3e50;color:white;display:flex;flex-direction:column;align-items:center;padding:calc(10px + env(safe-area-inset-top)) env(safe-area-inset-right) env(safe-area-inset-bottom) env(safe-area-inset-left);margin:0;box-sizing:border-box;min-height:100vh}h1{margin-bottom:15px;font-size:1.5rem}form{background:rgba(52, 73, 94, 0.8);backdrop-filter:blur(10px);-webkit-backdrop-filter:blur(10px);padding:20px;border-radius:20px;width:100%;max-width:400px;box-sizing:border-box;box-shadow:0 8px 32px rgba(0,0,0,0.3)}table{width:100%;border-collapse:separate;border-spacing:0 8px}td{padding:0 5px;text-align:center}td:first-child{text-align:left;font-weight:bold;font-size:14px;color:#bdc3c7;width:30%}input{width:100%;padding:12px;border-radius:10px;border:none;text-align:center;background-color:#ecf0f1;color:#2c3e50;font-weight:bold;font-size:16px;box-sizing:border-box;-webkit-appearance:none}.btn{display:block;margin-top:20px;padding:15px;background-color:#27ae60;color:white;border:none;border-radius:12px;font-size:18px;cursor:pointer;text-decoration:none;font-weight:bold;width:100%;text-align:center;box-sizing:border-box;box-shadow:0 4px 6px rgba(0,0,0,0.1)}.btn:active{transform:scale(0.98)}.btn-back{background-color:#95a5a6;margin-top:15px}.btn-back:active{background-color:#7f8c8d}</style>";
    html += "</head><body><h1>Configuration</h1>";
    if (request->hasParam("saved")) {
      html += "<div style='color:#2ecc71;margin-bottom:10px;font-weight:bold;background:rgba(46,204,113,0.2);padding:10px;border-radius:5px;width:100%;max-width:400px;text-align:center;box-sizing:border-box'>Settings Saved!</div>";
    }
    html += "<form action='/save' method='GET'><table>";
    html += "<tr><td>Action</td><td style='color:#bdc3c7;font-size:12px'>M1</td><td style='color:#bdc3c7;font-size:12px'>M2</td></tr>";
    
    auto addRow = [&](String label, String n1, int v1, String n2, int v2) {
      html += "<tr><td>" + label + "</td>";
      html += "<td><input type='number' name='" + n1 + "' value='" + String(v1) + "'></td>";
      html += "<td><input type='number' name='" + n2 + "' value='" + String(v2) + "'></td></tr>";
    };

    addRow("Forward", "f_m1", config.forward_m1, "f_m2", config.forward_m2);
    addRow("Backward", "b_m1", config.backward_m1, "b_m2", config.backward_m2);
    addRow("Left", "l_m1", config.left_m1, "l_m2", config.left_m2);
    addRow("Right", "r_m1", config.right_m1, "r_m2", config.right_m2);
    addRow("Fwd-Left", "fl_m1", config.forward_left_m1, "fl_m2", config.forward_left_m2);
    addRow("Fwd-Right", "fr_m1", config.forward_right_m1, "fr_m2", config.forward_right_m2);
    addRow("Bwd-Left", "bl_m1", config.backward_left_m1, "bl_m2", config.backward_left_m2);
    addRow("Bwd-Right", "br_m1", config.backward_right_m1, "br_m2", config.backward_right_m2);

    html += "</table><input type='submit' value='Save' class='btn'></form><a href='/' class='btn btn-back'>Back to Control</a></body></html>";
    
    request->send(200, "text/html", html); });

  server.on("/save", HTTP_GET, [](AsyncWebServerRequest *request)
            {
    if (request->hasParam("f_m1")) config.forward_m1 = request->getParam("f_m1")->value().toInt();
    if (request->hasParam("f_m2")) config.forward_m2 = request->getParam("f_m2")->value().toInt();
    if (request->hasParam("b_m1")) config.backward_m1 = request->getParam("b_m1")->value().toInt();
    if (request->hasParam("b_m2")) config.backward_m2 = request->getParam("b_m2")->value().toInt();
    if (request->hasParam("l_m1")) config.left_m1 = request->getParam("l_m1")->value().toInt();
    if (request->hasParam("l_m2")) config.left_m2 = request->getParam("l_m2")->value().toInt();
    if (request->hasParam("r_m1")) config.right_m1 = request->getParam("r_m1")->value().toInt();
    if (request->hasParam("r_m2")) config.right_m2 = request->getParam("r_m2")->value().toInt();
    if (request->hasParam("fl_m1")) config.forward_left_m1 = request->getParam("fl_m1")->value().toInt();
    if (request->hasParam("fl_m2")) config.forward_left_m2 = request->getParam("fl_m2")->value().toInt();
    if (request->hasParam("fr_m1")) config.forward_right_m1 = request->getParam("fr_m1")->value().toInt();
    if (request->hasParam("fr_m2")) config.forward_right_m2 = request->getParam("fr_m2")->value().toInt();
    if (request->hasParam("bl_m1")) config.backward_left_m1 = request->getParam("bl_m1")->value().toInt();
    if (request->hasParam("bl_m2")) config.backward_left_m2 = request->getParam("bl_m2")->value().toInt();
    if (request->hasParam("br_m1")) config.backward_right_m1 = request->getParam("br_m1")->value().toInt();
    if (request->hasParam("br_m2")) config.backward_right_m2 = request->getParam("br_m2")->value().toInt();

    preferences.putInt("f_m1", config.forward_m1);
    preferences.putInt("f_m2", config.forward_m2);
    preferences.putInt("b_m1", config.backward_m1);
    preferences.putInt("b_m2", config.backward_m2);
    preferences.putInt("l_m1", config.left_m1);
    preferences.putInt("l_m2", config.left_m2);
    preferences.putInt("r_m1", config.right_m1);
    preferences.putInt("r_m2", config.right_m2);
    preferences.putInt("fl_m1", config.forward_left_m1);
    preferences.putInt("fl_m2", config.forward_left_m2);
    preferences.putInt("fr_m1", config.forward_right_m1);
    preferences.putInt("fr_m2", config.forward_right_m2);
    preferences.putInt("bl_m1", config.backward_left_m1);
    preferences.putInt("bl_m2", config.backward_left_m2);
    preferences.putInt("br_m1", config.backward_right_m1);
    preferences.putInt("br_m2", config.backward_right_m2);

    request->redirect("/config?saved=1"); });

  server.begin();
}

void loop()
{
  dnsServer.processNextRequest();
  ws.cleanupClients();

  // Check for heartbeat timeout
  unsigned long last = lastHeartbeat;
  unsigned long now = millis();
  if (now - last > HEARTBEAT_TIMEOUT)
  {
    // Heartbeat lost - stop the motor immediately
    if (targetVelocityM1 != 0 || targetVelocityM2 != 0)
    {
      Serial.printf("Heartbeat timeout! millis: %lu, last: %lu\n", now, last);
      Serial.println("Heartbeat timeout! Stopping motors...");
      targetVelocityM1 = 0;
      targetVelocityM2 = 0;
      currentVelocityM1 = 0;
      currentVelocityM2 = 0;
      brakeMotor1();
      brakeMotor2();
    }
  }

  if (millis() - lastSpeedUpdate > speedInterval)
  {
    lastSpeedUpdate = millis();

    // Update Motor 1
    if (currentVelocityM1 < targetVelocityM1)
    {
      currentVelocityM1 += speedStep;
      if (currentVelocityM1 > targetVelocityM1)
        currentVelocityM1 = targetVelocityM1;
    }
    else if (currentVelocityM1 > targetVelocityM1)
    {
      currentVelocityM1 -= speedStep;
      if (currentVelocityM1 < targetVelocityM1)
        currentVelocityM1 = targetVelocityM1;
    }

    // Update Motor 2
    if (currentVelocityM2 < targetVelocityM2)
    {
      currentVelocityM2 += speedStep;
      if (currentVelocityM2 > targetVelocityM2)
        currentVelocityM2 = targetVelocityM2;
    }
    else if (currentVelocityM2 > targetVelocityM2)
    {
      currentVelocityM2 -= speedStep;
      if (currentVelocityM2 < targetVelocityM2)
        currentVelocityM2 = targetVelocityM2;
    }

    // Apply to Motor 1
    if (currentVelocityM1 > 0)
    {
      forwardMotor1();
      setMotor1Speed(currentVelocityM1);
    }
    else if (currentVelocityM1 < 0)
    {
      reverseMotor1();
      setMotor1Speed(-currentVelocityM1);
    }
    else
    {
      if (isCoasting)
      {
        coastMotor1();
      }
      else
      {
        brakeMotor1();
      }
    }

    // Apply to Motor 2
    if (currentVelocityM2 > 0)
    {
      forwardMotor2();
      setMotor2Speed(currentVelocityM2);
    }
    else if (currentVelocityM2 < 0)
    {
      reverseMotor2();
      setMotor2Speed(-currentVelocityM2);
    }
    else
    {
      if (isCoasting)
      {
        coastMotor2();
      }
      else
      {
        brakeMotor2();
      }
    }
  }
}