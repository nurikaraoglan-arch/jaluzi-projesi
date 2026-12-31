#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <Servo.h>
#include <EEPROM.h>
#include <ArduinoOTA.h>

// -----------------------------------
// WIFI
// -----------------------------------
const char* ssid = "Netmax-Karaoglan";
const char* password = "584nk773";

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

// -----------------------------------
// SERVO
// -----------------------------------
Servo servoMotor;

// -----------------------------------
// AYARLAR (RAM)
// -----------------------------------
int SERVO_OPEN_CMD  = 80;
int SERVO_CLOSE_CMD = 95;
int SERVO_STOP_CMD  = 89;

unsigned long OPEN_TIME  = 6000;
unsigned long CLOSE_TIME = 6500;

// -----------------------------------
// EEPROM STRUCT
// -----------------------------------
struct Config {
  int open_cmd;
  int close_cmd;
  unsigned long open_time;
  unsigned long close_time;
  uint32_t crc;
};

Config config;

// -----------------------------------
// WIFI WATCHDOG
// -----------------------------------
unsigned long lastWifiCheck = 0;

// -----------------------------------
// MODE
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
  sum += c.open_cmd;
  sum += c.close_cmd;
  sum += (c.open_time >> 8);
  sum += (c.close_time >> 8);
  return sum;
}

// -----------------------------------
// EEPROM SAVE
// -----------------------------------
void saveConfig()
{
  config.open_cmd = SERVO_OPEN_CMD;
  config.close_cmd = SERVO_CLOSE_CMD;
  config.open_time = OPEN_TIME;
  config.close_time = CLOSE_TIME;
  config.crc = calcCRC(config);

  EEPROM.put(0, config);
  EEPROM.commit();
}

// -----------------------------------
// EEPROM LOAD
// -----------------------------------
void loadConfig()
{
  EEPROM.get(0, config);

  if (config.crc != calcCRC(config))
  {
    SERVO_OPEN_CMD = 80;
    SERVO_CLOSE_CMD = 95;
    OPEN_TIME = 6000;
    CLOSE_TIME = 6500;
    return;
  }

  SERVO_OPEN_CMD = config.open_cmd;
  SERVO_CLOSE_CMD = config.close_cmd;
  OPEN_TIME = config.open_time;
  CLOSE_TIME = config.close_time;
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
// STOP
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
// OPEN
// -----------------------------------
void startOpen()
{
  if (digitalRead(LIMIT_OPEN) == LOW) return;

  servoPowerOn();
  servoMotor.attach(SERVO_PIN);
  delay(50);

  servoMotor.write(SERVO_OPEN_CMD);

  mode = OPENING;
  moveStartTime = millis();
}

// -----------------------------------
// CLOSE
// -----------------------------------
void startClose()
{
  if (digitalRead(LIMIT_CLOSE) == LOW) return;

  servoPowerOn();
  servoMotor.attach(SERVO_PIN);
  delay(50);

  servoMotor.write(SERVO_CLOSE_CMD);

  mode = CLOSING_MODE;
  moveStartTime = millis();
}

// -----------------------------------
// 🔧 CALIBRATION START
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
// CONTROL + CALIBRATION LOGIC
// -----------------------------------
void controlMovement()
{
  if (mode == IDLE) return;

  if (mode == OPENING && digitalRead(LIMIT_OPEN) == LOW)
  {
    stopServo();
    return;
  }

  if (mode == CLOSING_MODE && digitalRead(LIMIT_CLOSE) == LOW)
  {
    stopServo();
    return;
  }

  unsigned long elapsed = millis() - moveStartTime;

  if (mode == OPENING && elapsed >= OPEN_TIME)
  {
    stopServo();
    return;
  }

  if (mode == CLOSING_MODE && elapsed >= CLOSE_TIME)
  {
    stopServo();
    return;
  }

  // -----------------------------
  // CALIBRATION LOGIC
  // -----------------------------
  if (mode == CALIB_OPEN)
  {
    if (digitalRead(LIMIT_OPEN) == LOW)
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
    if (digitalRead(LIMIT_CLOSE) == LOW)
    {
      CLOSE_TIME = millis() - calibOpenStart;

      saveConfig();
      stopServo();
    }
  }
}

// -----------------------------------
// CONFIG API
// -----------------------------------
String getValue(String data, String key)
{
  int s = data.indexOf(key);
  if (s == -1) return "";

  s = data.indexOf(":", s);
  int e = data.indexOf(",", s);
  if (e == -1) e = data.indexOf("}", s);

  return data.substring(s + 1, e);
}

void handleConfig()
{
  if (!server.hasArg("plain"))
  {
    server.send(400, "text/plain", "no body");
    return;
  }

  String body = server.arg("plain");

  String open_cmd = getValue(body, "open_cmd");
  String close_cmd = getValue(body, "close_cmd");
  String open_time = getValue(body, "open_time");
  String close_time = getValue(body, "close_time");

  if (open_cmd != "") SERVO_OPEN_CMD = open_cmd.toInt();
  if (close_cmd != "") SERVO_CLOSE_CMD = close_cmd.toInt();
  if (open_time != "") OPEN_TIME = open_time.toInt();
  if (close_time != "") CLOSE_TIME = close_time.toInt();

  saveConfig();
  server.send(200, "text/plain", "saved");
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
// SETUP
// -----------------------------------
void setup()
{
  pinMode(LIMIT_OPEN, INPUT_PULLUP);
  pinMode(LIMIT_CLOSE, INPUT_PULLUP);

  pinMode(SERVO_POWER_PIN, OUTPUT);
  servoPowerOff();

  Serial.begin(115200);

  EEPROM.begin(512);
  loadConfig();

  WiFi.begin(ssid, password);

  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000)
    delay(300);

  WiFi.setSleepMode(WIFI_LIGHT_SLEEP);
  WiFi.setOutputPower(17.5);

  // ---------------- OTA SETUP ----------------
  ArduinoOTA.setHostname("jaluzi-esp");

  ArduinoOTA.begin();

  // ------------------------------------------
  server.on("/config", HTTP_POST, handleConfig);
  server.on("/calibrate", HTTP_GET, handleCalibrate);

  server.begin();
}

// -----------------------------------
// LOOP
// -----------------------------------
void loop()
{
  server.handleClient();
  controlMovement();

  ArduinoOTA.handle(); // ⭐ OTA ACTIVE

  if (millis() - lastWifiCheck > 5000)
  {
    lastWifiCheck = millis();
    if (WiFi.status() != WL_CONNECTED)
      WiFi.reconnect();
  }

  delay(10);
}
