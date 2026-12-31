#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <Servo.h>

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
// WEB SERVER
// -----------------------------------
ESP8266WebServer server(80);

// -----------------------------------
// WIFI WATCHDOG
// -----------------------------------
unsigned long lastWifiCheck = 0;
const unsigned long WIFI_CHECK_INTERVAL = 5000;

// -----------------------------------
// SERVO
// -----------------------------------
Servo servoMotor;

// -----------------------------------
// 🔧 DİNAMİK AYARLANABİLİR PARAMETRELER
// -----------------------------------
int SERVO_OPEN_CMD  = 80;
int SERVO_CLOSE_CMD = 95;
int SERVO_STOP_CMD  = 89;

unsigned long OPEN_TIME  = 6000;
unsigned long CLOSE_TIME = 6500;

// -----------------------------------
// BATTERY
// -----------------------------------
const float BATTERY_GAIN  = 3.72;
const float BATTERY_OFFSET = 0.03;

float batteryFiltered = 0;

// -----------------------------------
enum Mode
{
  IDLE,
  OPENING,
  CLOSING_MODE
};

Mode mode = IDLE;
unsigned long moveStartTime = 0;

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
// ADC STABLE READ
// -----------------------------------
float readAdcStable()
{
  const int N = 32;
  int values[N];
  long sum = 0;

  for (int i = 0; i < N; i++)
  {
    values[i] = analogRead(A0);
    delayMicroseconds(200);
  }

  for (int i = 0; i < N - 1; i++)
  {
    for (int j = i + 1; j < N; j++)
    {
      if (values[j] < values[i])
      {
        int t = values[i];
        values[i] = values[j];
        values[j] = t;
      }
    }
  }

  for (int i = 6; i < N - 6; i++)
    sum += values[i];

  return sum / float(N - 12);
}

// -----------------------------------
// BATTERY VOLTAGE
// -----------------------------------
float readBatteryVoltage()
{
  float raw = readAdcStable();

  float adcVoltage = raw * (1.075 / 1023.0);
  float voltage = (adcVoltage * BATTERY_GAIN) + BATTERY_OFFSET;

  batteryFiltered = (batteryFiltered == 0)
    ? voltage
    : (batteryFiltered * 0.85 + voltage * 0.15);

  return batteryFiltered;
}

// -----------------------------------
// WIFI RECONNECT
// -----------------------------------
void wifiReconnect()
{
  if (WiFi.status() == WL_CONNECTED)
    return;

  WiFi.disconnect();
  delay(200);
  WiFi.begin(ssid, password);
}

// -----------------------------------
// SERVO STOP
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
  if (digitalRead(LIMIT_OPEN) == LOW)
    return;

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
  if (digitalRead(LIMIT_CLOSE) == LOW)
    return;

  servoPowerOn();
  servoMotor.attach(SERVO_PIN);
  delay(50);

  servoMotor.write(SERVO_CLOSE_CMD);

  mode = CLOSING_MODE;
  moveStartTime = millis();
}

// -----------------------------------
// CONTROL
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
}

// -----------------------------------
// HTML
// -----------------------------------
String getHTML()
{
  String html;

  html += "<!DOCTYPE html><html><head>";
  html += "<meta charset='utf-8'>";
  html += "<meta name='viewport' content='width=device-width, initial-scale=1'>";
  html += "<title>Jaluzi</title>";

  html += "<style>";
  html += "body{font-family:Arial;text-align:center;background:#111;color:#fff;margin-top:50px;}";
  html += "button{width:220px;height:70px;font-size:22px;margin:10px;border-radius:12px;}";
  html += ".g{background:#27ae60;color:white;}";
  html += ".r{background:#c0392b;color:white;}";
  html += ".y{background:#f39c12;color:white;}";
  html += "</style></head><body>";

  html += "<h2>JALUZI KONTROL</h2>";

  html += "<p>Durum: ";
  if (mode == IDLE) html += "BEKLEME";
  if (mode == OPENING) html += "ACILIYOR";
  if (mode == CLOSING_MODE) html += "KAPANIYOR";
  html += "</p>";

  html += "<a href='/open'><button class='g'>AC</button></a><br>";
  html += "<a href='/close'><button class='r'>KAPAT</button></a><br>";
  html += "<a href='/stop'><button class='y'>DUR</button></a>";

  html += "</body></html>";

  return html;
}

// -----------------------------------
// HANDLERS
// -----------------------------------
void handleRoot() { server.send(200, "text/html", getHTML()); }
void handleOpen() { startOpen(); server.send(200, "text/html", getHTML()); }
void handleClose() { startClose(); server.send(200, "text/html", getHTML()); }
void handleStop() { stopServo(); server.send(200, "text/html", getHTML()); }

// -----------------------------------
// 🔧 AYAR GÜNCELLEME ENDPOINT (ANDROID)
// -----------------------------------
void handleSet()
{
  if (!server.hasArg("plain"))
  {
    server.send(400, "text/plain", "no body");
    return;
  }

  String body = server.arg("plain");

  // çok basit parse (Arduino JSON library kullanmadan)
  if (body.indexOf("open_cmd") > 0)
  {
    int idx = body.indexOf("open_cmd");
    SERVO_OPEN_CMD = body.substring(idx + 10).toInt();
  }

  if (body.indexOf("close_cmd") > 0)
  {
    int idx = body.indexOf("close_cmd");
    SERVO_CLOSE_CMD = body.substring(idx + 11).toInt();
  }

  if (body.indexOf("open_time") > 0)
  {
    int idx = body.indexOf("open_time");
    OPEN_TIME = body.substring(idx + 11).toInt();
  }

  if (body.indexOf("close_time") > 0)
  {
    int idx = body.indexOf("close_time");
    CLOSE_TIME = body.substring(idx + 12).toInt();
  }

  server.send(200, "text/plain", "OK");
}

// -----------------------------------
// BATTERY API
// -----------------------------------
void handleBattery()
{
  float v = readBatteryVoltage();

  String html;
  html += "<html><body style='font-family:Arial;text-align:center;margin-top:50px'>";
  html += "<h1>Pil Durumu</h1>";
  html += "<h2>" + String(v, 2) + " V</h2>";
  html += "<br><a href='/'>Geri</a></body></html>";

  server.send(200, "text/html", html);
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

  WiFi.begin(ssid, password);

  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000)
    delay(300);

  WiFi.setSleepMode(WIFI_LIGHT_SLEEP);
  WiFi.setOutputPower(17.5);

  server.on("/", handleRoot);
  server.on("/open", handleOpen);
  server.on("/close", handleClose);
  server.on("/stop", handleStop);
  server.on("/battery", handleBattery);

  // ⭐ YENİ ENDPOINT
  server.on("/set", HTTP_POST, handleSet);

  server.begin();
}

// -----------------------------------
// LOOP
// -----------------------------------
void loop()
{
  server.handleClient();
  controlMovement();

  if (millis() - lastWifiCheck > WIFI_CHECK_INTERVAL)
  {
    lastWifiCheck = millis();
    wifiReconnect();
  }

  delay(10);
}
