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
// SERVO
// -----------------------------------
Servo servoMotor;

// -----------------------------------
// SERVO KOMUTLARI
// -----------------------------------
const int SERVO_OPEN_CMD  = 80;
const int SERVO_CLOSE_CMD = 95;
const int SERVO_STOP_CMD  = 89;

// -----------------------------------
// ZAMANLAR
// -----------------------------------
unsigned long OPEN_TIME  = 6000;
unsigned long CLOSE_TIME = 6500;

// -----------------------------------
// BATARYA KALİBRASYONU
// -----------------------------------
const float BATTERY_CAL = 3.70;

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
// SERVO GÜÇ KONTROL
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
// BATARYA ÖLÇÜMÜ
// -----------------------------------
float readBatteryVoltage()
{
  long total = 0;

  for (int i = 0; i < 20; i++)
  {
    total += analogRead(A0);
    delay(5);
  }

  float raw = total / 20.0;

  float adcVoltage = raw * (1.075 / 1023.0);

  float batteryVoltage = adcVoltage * BATTERY_CAL;

  return batteryVoltage;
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
// HAREKET KONTROL
// -----------------------------------
void controlMovement()
{
  if (mode == IDLE)
    return;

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
  html += "<a href='/stop'><button class='y'>DUR</button></a><br>";
  html += "<a href='/battery'><button class='y'>PIL</button></a>";

  html += "</body></html>";

  return html;
}

// -----------------------------------
// HANDLERS
// -----------------------------------
void handleRoot()
{
  server.send(200, "text/html", getHTML());
}

void handleOpen()
{
  startOpen();
  server.send(200, "text/html", getHTML());
}

void handleClose()
{
  startClose();
  server.send(200, "text/html", getHTML());
}

void handleStop()
{
  stopServo();
  server.send(200, "text/html", getHTML());
}

// -----------------------------------
// ANDROID İÇİN API
// -----------------------------------
void handleBatteryApi()
{
  server.send(200, "text/plain", String(readBatteryVoltage(), 2));
}

// -----------------------------------
// BATARYA SAYFASI
// -----------------------------------
void handleBattery()
{
  float batteryVoltage = readBatteryVoltage();

  String html;

  html += "<html><body style='font-family:Arial;text-align:center;margin-top:50px'>";
  html += "<h1>Pil Durumu</h1>";
  html += "<h2>";
  html += String(batteryVoltage, 2);
  html += " V</h2>";
  html += "<br><a href='/'>Geri</a>";
  html += "</body></html>";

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

  while (WiFi.status() != WL_CONNECTED)
  {
    delay(300);
  }

  // ⭐ WIFI POWER SAVE EKLENDİ
  WiFi.setSleepMode(WIFI_LIGHT_SLEEP);
  WiFi.setOutputPower(17.5);

  server.on("/", handleRoot);
  server.on("/open", handleOpen);
  server.on("/close", handleClose);
  server.on("/stop", handleStop);
  server.on("/battery", handleBattery);
  server.on("/batteryapi", handleBatteryApi);

  server.begin();
}

// -----------------------------------
// LOOP
// -----------------------------------
void loop()
{
  server.handleClient();
  controlMovement();
  delay(10);
}
