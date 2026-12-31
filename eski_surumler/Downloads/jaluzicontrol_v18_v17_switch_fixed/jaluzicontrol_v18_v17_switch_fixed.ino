#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266HTTPUpdateServer.h>
#include <Servo.h>
#include <EEPROM.h>
#include <ArduinoOTA.h>
#include <ArduinoJson.h>
#include <time.h>
#include <WiFiUdp.h>

// -----------------------------------
// WIFI (DEFAULT - fallback)
// -----------------------------------
char ssid[32] = "Netmax-Karaoglan";
char password[32] = "584nk773";


// -----------------------------------
// AP MODE
// -----------------------------------
const char* ap_ssid = "JALUZI-SETUP";
const char* ap_pass = "12345678";

bool apMode = false;

// -----------------------------------
// PINLER
// -----------------------------------
#define SERVO_PIN         14
#define SERVO_POWER_PIN   16
#define LIMIT_OPEN        12
#define LIMIT_CLOSE       13

// -----------------------------------
// SERVER
// -----------------------------------
ESP8266WebServer server(80);
ESP8266HTTPUpdateServer httpUpdater;
// -----------------------------------
// SERVO
// -----------------------------------
Servo servoMotor;

// -----------------------------------
// AYARLAR
// -----------------------------------
int SERVO_OPEN_CMD  = 80;
int SERVO_CLOSE_CMD = 95;
int SERVO_STOP_CMD  = 89;

unsigned long OPEN_TIME  = 6000;
unsigned long CLOSE_TIME = 6500;

// -----------------------------------
// BATARYA
// -----------------------------------
#define BATTERY_CAL 1.00

// -----------------------------------
// EEPROM STRUCT
// -----------------------------------
struct Config {
  char ssid[32];
  char pass[32];

  int open_cmd;
  int close_cmd;
  unsigned long open_time;
  unsigned long close_time;

  char device_id[16];  // Unique device ID
  char device_name[32]; // User-friendly device name

  uint32_t crc;
};

struct Schedule {
  int hour;
  int minute;
  char action[8]; // "open" or "close"
  bool enabled;
  uint8_t days; // bit mask: bit 0 = Sunday, bit 1 = Monday, ..., bit 6 = Saturday
};

#define MAX_SCHEDULES 8
#define EEPROM_CONFIG_START 0
#define EEPROM_SCHEDULES_START sizeof(Config)

Config config;
Schedule schedules[MAX_SCHEDULES];
int scheduleCount = 0;

char deviceId[16] = "";     // Runtime device ID
char deviceName[32] = "";   // Runtime device name

unsigned long lastNtpSync = 0;
unsigned long lastScheduleCheck = 0;
unsigned long bootTime = 0;
unsigned long lastUdpBroadcast = 0;

WiFiUDP udp;
const int UDP_PORT = 4210;
const char* DISCOVERY_REQUEST = "JALUZI_DISCOVERY_REQ";
const char* DISCOVERY_RESPONSE = "JALUZI_DISCOVERY_RESP";
const char* DISCOVERY_BROADCAST = "JALUZI_DISCOVERY_BCAST";

// -----------------------------------
// INFO API
// -----------------------------------
void handleInfo()
{
  String json = "{";

  json += "\"device\":\"Jaluzi Motor\",";
  json += "\"version\":\"1.0\",";
  json += "\"ip\":\"";
  json += WiFi.localIP().toString();
  json += "\",";
  json += "\"status\":\"online\"";

  json += "}";

  server.send(200, "application/json", json);
}




// -----------------------------------
// BATARYA OKUMA
// -----------------------------------
float readBatteryVoltage()
{
  long total = 0;
  for (int i = 0; i < 20; i++)
  {
    total += analogRead(A0);
    delay(2);
  }

  float raw = total / 20.0;
  float adcVoltage = raw * (0.928 / 1023.0);
  float batteryVoltage = adcVoltage * ((660.0 + 205.0) / 205.0);
  batteryVoltage *= BATTERY_CAL;
  return batteryVoltage;
}

void handleBattery()
{
  int raw = analogRead(A0);
  Serial.print("RAW ADC: ");
  Serial.println(raw);

  float v = readBatteryVoltage();
  int percent = map((int)(v * 100), 330, 420, 0, 100);
  percent = constrain(percent, 0, 100);

  String json = "{";
  json += "\"voltage\":" + String(v,2) + ",";
  json += "\"percent\":" + String(percent);
  json += "}";

  server.send(200, "application/json", json);
}

// -----------------------------------
unsigned long lastWifiCheck = 0;

// -----------------------------------
enum Mode { IDLE, OPENING, CLOSING_MODE, CALIB_OPEN, CALIB_CLOSE };
Mode mode = IDLE;

unsigned long moveStartTime = 0;
unsigned long calibOpenStart = 0;

// -----------------------------------
// CRC
// -----------------------------------
uint32_t calcCRC(Config &c)
{
  uint32_t sum = 0;
  for (int i = 0; i < 32; i++) sum += c.ssid[i];
  for (int i = 0; i < 32; i++) sum += c.pass[i];
  sum += c.open_cmd;
  sum += c.close_cmd;
  sum += (c.open_time >> 8);
  sum += (c.close_time >> 8);
  for (int i = 0; i < 16; i++) sum += c.device_id[i];
  for (int i = 0; i < 32; i++) sum += c.device_name[i];
  return sum;
}

// -----------------------------------
// EEPROM SAVE
// -----------------------------------
void saveConfig()
{
  strncpy(config.ssid, ssid, 32);
  strncpy(config.pass, password, 32);

  config.open_cmd = SERVO_OPEN_CMD;
  config.close_cmd = SERVO_CLOSE_CMD;
  config.open_time = OPEN_TIME;
  config.close_time = CLOSE_TIME;
  strncpy(config.device_id, deviceId, 16);
  strncpy(config.device_name, deviceName, 32);
  config.crc = calcCRC(config);

  EEPROM.put(EEPROM_CONFIG_START, config);
  EEPROM.commit();
}

// -----------------------------------
// EEPROM LOAD
// -----------------------------------
void loadConfig()
{
  EEPROM.get(EEPROM_CONFIG_START, config);

  if (config.crc != calcCRC(config))
    return;

  strncpy(ssid, config.ssid, 32);
  strncpy(password, config.pass, 32);

  SERVO_OPEN_CMD = config.open_cmd;
  SERVO_CLOSE_CMD = config.close_cmd;
  OPEN_TIME = config.open_time;
  CLOSE_TIME = config.close_time;
  strncpy(deviceId, config.device_id, 16);
  strncpy(deviceName, config.device_name, 32);
}

// -----------------------------------
// SCHEDULES EEPROM SAVE
// -----------------------------------
void saveSchedules()
{
  EEPROM.put(EEPROM_SCHEDULES_START, schedules);
  EEPROM.put(EEPROM_SCHEDULES_START + sizeof(schedules), scheduleCount);
  EEPROM.commit();
}

// -----------------------------------
// SCHEDULES EEPROM LOAD
// -----------------------------------
void loadSchedules()
{
  EEPROM.get(EEPROM_SCHEDULES_START, schedules);
  EEPROM.get(EEPROM_SCHEDULES_START + sizeof(schedules), scheduleCount);

  if (scheduleCount > MAX_SCHEDULES || scheduleCount < 0)
    scheduleCount = 0;
}

// -----------------------------------
// SERVO POWER
// -----------------------------------
void servoPowerOn()
{
  digitalWrite(SERVO_POWER_PIN, HIGH);
  delay(80);
}

void servoPowerOff()
{
  digitalWrite(SERVO_POWER_PIN, LOW);
}

// -----------------------------------
void stopServo()
{
  servoMotor.write(SERVO_STOP_CMD);
  delay(100);

  servoMotor.detach();
  servoPowerOff();

  mode = IDLE;
}

// -----------------------------------
void startOpen()
{
  // Switch boştayken LOW (GND), basınca HIGH (açık devre)
  if (digitalRead(LIMIT_OPEN) == HIGH) return;

  servoPowerOn();
  servoMotor.attach(SERVO_PIN);
  delay(50);

  servoMotor.write(SERVO_OPEN_CMD);

  mode = OPENING;
  moveStartTime = millis();
}

// -----------------------------------
void startClose()
{
  // Switch boştayken LOW (GND), basınca HIGH (açık devre)
  if (digitalRead(LIMIT_CLOSE) == HIGH) return;

  servoPowerOn();
  servoMotor.attach(SERVO_PIN);
  delay(50);

  servoMotor.write(SERVO_CLOSE_CMD);

  mode = CLOSING_MODE;
  moveStartTime = millis();
}

// -----------------------------------
void startCalibration()
{
  servoPowerOn();
  servoMotor.attach(SERVO_PIN);
  delay(50);

  calibOpenStart = millis();
  mode = CALIB_OPEN;

  servoMotor.write(SERVO_OPEN_CMD);
}

// -----------------------------------
void controlMovement()
{
  if (mode == IDLE) return;

  // Switch boştayken LOW (GND), basınca HIGH (açık devre)
  if (mode == OPENING && digitalRead(LIMIT_OPEN) == HIGH)
    stopServo();

  if (mode == CLOSING_MODE && digitalRead(LIMIT_CLOSE) == HIGH)
    stopServo();

  unsigned long elapsed = millis() - moveStartTime;

  if (mode == OPENING && elapsed >= OPEN_TIME)
    stopServo();

  if (mode == CLOSING_MODE && elapsed >= CLOSE_TIME)
    stopServo();

  if (mode == CALIB_OPEN)
  {
    if (digitalRead(LIMIT_OPEN) == HIGH)
    {
      OPEN_TIME = millis() - calibOpenStart;
      delay(300);
      calibOpenStart = millis();
      mode = CALIB_CLOSE;
      servoMotor.write(SERVO_CLOSE_CMD);
    }
  }
  else if (mode == CALIB_CLOSE)
  {
    if (digitalRead(LIMIT_CLOSE) == HIGH)
    {
      CLOSE_TIME = millis() - calibOpenStart;
      saveConfig();
      stopServo();
    }
  }
}

// -----------------------------------
// NTP SYNC
// -----------------------------------
void syncNTP()
{
  configTime(3 * 3600, 0, "pool.ntp.org", "time.nist.gov");
  Serial.println("NTP sync started");

  time_t now = time(nullptr);
  if (now > 10000)
  {
    Serial.println("NTP sync successful");
    lastNtpSync = millis();
  }
  else
  {
    Serial.println("NTP sync failed");
  }
}

// -----------------------------------
// SCHEDULE CHECK
// -----------------------------------
void checkSchedules()
{
  time_t now = time(nullptr);
  if (now < 10000) return; // NTP not synced

  struct tm* timeinfo = localtime(&now);
  int currentHour = timeinfo->tm_hour;
  int currentMinute = timeinfo->tm_min;
  int currentDayOfWeek = timeinfo->tm_wday; // 0 = Sunday, 1 = Monday, ..., 6 = Saturday

  for (int i = 0; i < scheduleCount; i++)
  {
    if (!schedules[i].enabled) continue;

    // Check if schedule is for current day
    if ((schedules[i].days & (1 << currentDayOfWeek)) == 0) continue;

    if (schedules[i].hour == currentHour && schedules[i].minute == currentMinute)
    {
      if (strcmp(schedules[i].action, "open") == 0)
      {
        if (mode == IDLE) startOpen();
      }
      else if (strcmp(schedules[i].action, "close") == 0)
      {
        if (mode == IDLE) startClose();
      }
    }
  }
}

// -----------------------------------
// UDP DISCOVERY REQUEST HANDLER
// -----------------------------------
void handleUdpRequest()
{
  if (apMode) return;

  int packetSize = udp.parsePacket();
  if (packetSize > 0)
  {
    char packetBuffer[packetSize];
    udp.read(packetBuffer, packetSize);
    String request = String(packetBuffer);

    if (request == DISCOVERY_REQUEST)
    {
      String response = DISCOVERY_RESPONSE;
      response += ":";
      response += WiFi.localIP().toString();
      response += ":";
      response += String(deviceId);
      response += ":";
      response += String(deviceName);

      udp.beginPacket(udp.remoteIP(), udp.remotePort());
      udp.write(response.c_str());
      udp.endPacket();

      Serial.println("UDP discovery request from: " + udp.remoteIP().toString());
      Serial.println("UDP discovery response sent: " + response);
    }
  }
}

// -----------------------------------
// UDP DISCOVERY BROADCAST (first 30 seconds after boot)
// -----------------------------------
void sendUdpBroadcast()
{
  if (apMode) return;

  String message = DISCOVERY_BROADCAST;
  message += ":";
  message += WiFi.localIP().toString();
  message += ":";
  message += String(deviceId);
  message += ":";
  message += String(deviceName);

  udp.beginPacket("255.255.255.255", UDP_PORT);
  udp.write(message.c_str());
  udp.endPacket();

  Serial.println("UDP broadcast sent: " + message);
}

// -----------------------------------
// CONFIG SAVE (WiFi from APP)
// -----------------------------------
void handleConfig()
{
  String body = server.arg("plain");

  StaticJsonDocument<256> doc;
  DeserializationError error = deserializeJson(doc, body);

  if (error)
  {
    server.send(400, "text/plain", "json error");
    return;
  }

  bool wifiChanged = false;

  if (doc.containsKey("ssid"))
  {
    strlcpy(ssid, doc["ssid"], sizeof(ssid));
    wifiChanged = true;
  }

  if (doc.containsKey("pass"))
  {
    strlcpy(password, doc["pass"], sizeof(password));
    wifiChanged = true;
  }

  if (doc.containsKey("open_cmd"))
    SERVO_OPEN_CMD = doc["open_cmd"];

  if (doc.containsKey("close_cmd"))
    SERVO_CLOSE_CMD = doc["close_cmd"];

  if (doc.containsKey("open_time"))
    OPEN_TIME = doc["open_time"];

  if (doc.containsKey("close_time"))
    CLOSE_TIME = doc["close_time"];

  if (doc.containsKey("device_id"))
    strlcpy(deviceId, doc["device_id"], sizeof(deviceId));

  if (doc.containsKey("device_name"))
    strlcpy(deviceName, doc["device_name"], sizeof(deviceName));

  saveConfig();

  server.send(200, "text/plain", "saved");

  if (wifiChanged)
  {
    delay(1000);
    ESP.restart();
  }
}

void handleGetConfig()
{
  String json = "{";
  json += "\"open_cmd\":" + String(SERVO_OPEN_CMD) + ",";
  json += "\"close_cmd\":" + String(SERVO_CLOSE_CMD) + ",";
  json += "\"open_time\":" + String(OPEN_TIME) + ",";
  json += "\"close_time\":" + String(CLOSE_TIME) + ",";
  json += "\"device_id\":\"" + String(deviceId) + "\",";
  json += "\"device_name\":\"" + String(deviceName) + "\"";
  json += "}";

  server.send(200, "application/json", json);
}

// -----------------------------------
// OPEN API
// -----------------------------------
void handleOpen()
{
  startOpen();
  server.send(200, "text/plain", "ok");
}

// -----------------------------------
// CLOSE API
// -----------------------------------
void handleClose()
{
  startClose();
  server.send(200, "text/plain", "ok");
}

// -----------------------------------
// STOP API
// -----------------------------------
void handleStop()
{
  stopServo();
  server.send(200, "text/plain", "ok");
}

// -----------------------------------
// CALIBRATION API
// -----------------------------------
void handleCalibrate()
{
  startCalibration();
  server.send(200, "text/plain", "calibration started");
}

// -----------------------------------
// STATUS API
// -----------------------------------
void handleStatus()
{
  String modeText = "idle";

  if (mode == OPENING)
    modeText = "opening";

  if (mode == CLOSING_MODE)
    modeText = "closing";

  if (mode == CALIB_OPEN || mode == CALIB_CLOSE)
    modeText = "calibrating";

  String json = "{";
  json += "\"mode\":\"" + modeText + "\"";
  json += "}";

  server.send(200, "application/json", json);
}

// -----------------------------------
// SCHEDULES API
// -----------------------------------
void handleGetSchedules()
{
  String json = "[";
  for (int i = 0; i < scheduleCount; i++)
  {
    if (i > 0) json += ",";
    json += "{";
    json += "\"hour\":" + String(schedules[i].hour) + ",";
    json += "\"minute\":" + String(schedules[i].minute) + ",";
    json += "\"action\":\"" + String(schedules[i].action) + "\",";
    json += "\"enabled\":" + String(schedules[i].enabled ? "true" : "false") + ",";
    json += "\"days\":" + String(schedules[i].days);
    json += "}";
  }
  json += "]";

  server.send(200, "application/json", json);
}

void handleSaveSchedules()
{
  String body = server.arg("plain");

  StaticJsonDocument<512> doc;
  DeserializationError error = deserializeJson(doc, body);

  if (error)
  {
    server.send(400, "text/plain", "json error");
    return;
  }

  JsonArray arr = doc.as<JsonArray>();
  scheduleCount = 0;

  for (JsonObject item : arr)
  {
    if (scheduleCount >= MAX_SCHEDULES) break;

    schedules[scheduleCount].hour = item["hour"];
    schedules[scheduleCount].minute = item["minute"];
    strlcpy(schedules[scheduleCount].action, item["action"], 8);
    schedules[scheduleCount].enabled = item["enabled"];
    schedules[scheduleCount].days = item["days"];
    scheduleCount++;
  }

  saveSchedules();
  server.send(200, "text/plain", "schedules saved");
}

// -----------------------------------
// OTA UPDATE API
// -----------------------------------
void handleOtaUpdate()
{
  HTTPUpload& upload = server.upload();

  if (upload.status == UPLOAD_FILE_START)
  {
    Serial.println("OTA Update Started");
    WiFiClient client = server.client();
    client.setTimeout(60000); // 60 seconds timeout
  }
  else if (upload.status == UPLOAD_FILE_WRITE)
  {
    // ArduinoOTA handles the update automatically
  }
  else if (upload.status == UPLOAD_FILE_END)
  {
    Serial.println("OTA Update Finished");
    server.send(200, "text/plain", "OTA Update Successful");
    delay(1000);
    ESP.restart();
  }
  else if (upload.status == UPLOAD_FILE_ABORTED)
  {
    Serial.println("OTA Update Aborted");
    server.send(400, "text/plain", "OTA Update Aborted");
  }
}

// -----------------------------------
// OTA UPDATE STATUS API
// -----------------------------------
void handleOtaStatus()
{
  String json = "{";
  json += "\"status\":\"ready\"";
  json += "}";

  server.send(200, "application/json", json);
}

// -----------------------------------
// AP MODE
// -----------------------------------
void handleRoot()
{
  String html =
    "<html><body style='font-family:Arial'>"
    "<h2>WiFi Setup</h2>"
    "<form action='/save' method='POST'>"
    "SSID:<br><input name='ssid'><br>"
    "PASS:<br><input name='pass'><br><br>"
    "<button>Save</button>"
    "</form></body></html>";

  server.send(200, "text/html", html);
}

void handleSave()
{
  String s = server.arg("ssid");
  String p = server.arg("pass");

  s.toCharArray(ssid, 32);
  p.toCharArray(password, 32);

  saveConfig();

  server.send(200, "text/plain", "saved rebooting...");
  delay(500);
  ESP.restart();
}

// -----------------------------------
// START AP MODE
// -----------------------------------
void startAPMode()
{
  WiFi.disconnect();
  WiFi.mode(WIFI_AP);

  WiFi.softAP(ap_ssid, ap_pass);

  server.on("/", handleRoot);
  server.on("/save", HTTP_POST, handleSave);
  server.on("/battery", HTTP_GET, handleBattery);
  server.on("/info", HTTP_GET, handleInfo);
  server.on("/status", HTTP_GET, handleStatus);
server.on("/battery", HTTP_GET, handleBattery);

  server.on("/factoryreset", HTTP_POST, handleFactoryReset);

  server.begin();

  apMode = true;
}

// -----------------------------------
// START CLIENT MODE
// -----------------------------------
void startClientMode()
{
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  unsigned long t0 = millis();

  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000)
    delay(300);

  if (WiFi.status() != WL_CONNECTED)
  {
    startAPMode();
    return;
  }

  apMode = false;

  ArduinoOTA.setHostname("jaluzi-esp");
  ArduinoOTA.begin();

  // WiFi Sleep Mode - Pil tüketimini azaltmak için
  WiFi.setSleepMode(WIFI_LIGHT_SLEEP);

  httpUpdater.setup(&server);
  udp.begin(UDP_PORT);


server.on("/open", HTTP_GET, handleOpen);
server.on("/close", HTTP_GET, handleClose);
server.on("/stop", HTTP_GET, handleStop);

server.on("/status", HTTP_GET, handleStatus);
server.on("/battery", HTTP_GET, handleBattery);
server.on("/info", HTTP_GET, handleInfo);

server.on("/calibrate", HTTP_GET, handleCalibrate);

server.on("/config", HTTP_POST, handleConfig);
server.on("/config", HTTP_GET, handleGetConfig);

server.on("/schedules", HTTP_GET, handleGetSchedules);
server.on("/schedules", HTTP_POST, handleSaveSchedules);

server.on("/ota", HTTP_POST, handleOtaUpdate);
server.on("/ota", HTTP_GET, handleOtaStatus);

server.on("/factoryreset", HTTP_POST, handleFactoryReset);

  server.begin();
}

// -----------------------------------
// SETUP
// -----------------------------------

void handleFactoryReset()
{
  Serial.println("Factory reset");

  memset(ssid, 0, sizeof(ssid));
  memset(password, 0, sizeof(password));

  SERVO_OPEN_CMD = 80;
  SERVO_CLOSE_CMD = 95;
  OPEN_TIME = 6000;
  CLOSE_TIME = 6500;

  memset(deviceId, 0, sizeof(deviceId));
  memset(deviceName, 0, sizeof(deviceName));

  saveConfig();

  server.send(200, "text/plain", "factory reset");

  delay(1000);
  ESP.restart();
}

void setup()
{
  // Switch boştayken LOW (GND), basınca HIGH (açık devre)
  pinMode(LIMIT_OPEN, INPUT);
  pinMode(LIMIT_CLOSE, INPUT);

  pinMode(SERVO_POWER_PIN, OUTPUT);
  servoPowerOff();

  EEPROM.begin(512);
  loadConfig();
  loadSchedules();

  Serial.begin(115200);

  // Generate device ID if empty (using MAC address)
  if (strlen(deviceId) == 0)
  {
    String mac = WiFi.macAddress();
    mac.replace(":", "");
    strlcpy(deviceId, mac.substring(0, 12).c_str(), 16);
    strlcpy(deviceName, "Jaluzi", 32);
    saveConfig();
  }

  bootTime = millis();

  startClientMode();
}

// -----------------------------------
// LOOP
// -----------------------------------
void loop()
{
  server.handleClient();
  controlMovement();

  if (!apMode)
    ArduinoOTA.handle();

  if (!apMode && millis() - lastWifiCheck > 5000)
  {
    lastWifiCheck = millis();

    if (WiFi.status() != WL_CONNECTED)
    {
      // 🔥 kritik düzeltme: direkt reconnect değil fallback
      startClientMode();
    }
  }

  // NTP sync every hour
  if (!apMode && (millis() - lastNtpSync > 3600000 || lastNtpSync == 0))
  {
    syncNTP();
  }

  // Check schedules every minute
  if (!apMode && millis() - lastScheduleCheck > 60000)
  {
    lastScheduleCheck = millis();
    checkSchedules();
  }

  // Handle UDP discovery requests
  if (!apMode)
  {
    handleUdpRequest();
  }

  // Send UDP broadcast for first 30 seconds after boot (every 5 seconds)
  if (!apMode && (millis() - bootTime < 30000))
  {
    if (millis() - lastUdpBroadcast > 5000)
    {
      lastUdpBroadcast = millis();
      sendUdpBroadcast();
    }
  }

  delay(10);
}
