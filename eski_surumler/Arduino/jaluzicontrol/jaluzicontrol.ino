#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <Servo.h>

// -----------------------------------
// WIFI
// -----------------------------------
const char* ssid = "Netmax-Karaoglan";
const char* password = "584nk773";

// -----------------------------------
// WEB SERVER
// -----------------------------------
ESP8266WebServer server(80);

// -----------------------------------
// SERVO
// -----------------------------------
#define SERVO_PIN 14

Servo servoMotor;

// -----------------------------------
// SERVO KOMUTLARI
// -----------------------------------
const int SERVO_OPEN_CMD  = 85;
const int SERVO_CLOSE_CMD = 91;
const int SERVO_STOP_CMD  = 89;

// -----------------------------------
// HAREKET SURELERI
// -----------------------------------
unsigned long OPEN_TIME  = 6000;
unsigned long CLOSE_TIME = 6500;

// -----------------------------------
enum Mode {
  IDLE,
  OPENING,
  CLOSING_MODE
};

Mode mode = IDLE;

unsigned long moveStartTime = 0;

// -----------------------------------
// HTML SAYFASI
// -----------------------------------
String getHTML() {

  String html = "";

  html += "<!DOCTYPE html>";
  html += "<html>";
  html += "<head>";
  html += "<meta charset='utf-8'>";
  html += "<meta name='viewport' content='width=device-width, initial-scale=1'>";
  html += "<title>Jaluzi Kontrol</title>";

  html += "<style>";
  html += "body{font-family:Arial;text-align:center;background:#111;color:white;margin-top:50px;}";
  html += "button{width:200px;height:70px;font-size:24px;margin:15px;border:none;border-radius:15px;}";
  html += ".open{background:#27ae60;color:white;}";
  html += ".close{background:#c0392b;color:white;}";
  html += ".stop{background:#f39c12;color:white;}";
  html += "</style>";

  html += "</head>";
  html += "<body>";

  html += "<h1>JALUZI KONTROL</h1>";

  html += "<p>";

  if (mode == IDLE) {
    html += "Durum: BEKLEMEDE";
  }

  if (mode == OPENING) {
    html += "Durum: ACILIYOR";
  }

  if (mode == CLOSING_MODE) {
    html += "Durum: KAPANIYOR";
  }

  html += "</p>";

  html += "<a href='/open'><button class='open'>AC</button></a><br>";
  html += "<a href='/close'><button class='close'>KAPAT</button></a><br>";
  html += "<a href='/stop'><button class='stop'>DUR</button></a>";

  html += "</body>";
  html += "</html>";

  return html;
}

// -----------------------------------
// SERVO DURDUR
// -----------------------------------
void stopServo(const String& reason) {

  servoMotor.write(SERVO_STOP_CMD);

  mode = IDLE;

  Serial.print("SERVO DURDU | ");
  Serial.println(reason);
}

// -----------------------------------
// AC
// -----------------------------------
void startOpen() {

  servoMotor.write(SERVO_OPEN_CMD);

  mode = OPENING;

  moveStartTime = millis();

  Serial.println("ACMA BASLADI");
}

// -----------------------------------
// KAPAT
// -----------------------------------
void startClose() {

  servoMotor.write(SERVO_CLOSE_CMD);

  mode = CLOSING_MODE;

  moveStartTime = millis();

  Serial.println("KAPAMA BASLADI");
}

// -----------------------------------
// HAREKET KONTROL
// -----------------------------------
void controlMovement() {

  if (mode == IDLE) return;

  unsigned long elapsed = millis() - moveStartTime;

  if (mode == OPENING) {

    if (elapsed >= OPEN_TIME) {

      stopServo("Tam acma suresi tamamlandi");

      return;
    }
  }

  if (mode == CLOSING_MODE) {

    if (elapsed >= CLOSE_TIME) {

      stopServo("Tam kapama suresi tamamlandi");

      return;
    }
  }
}

// -----------------------------------
// WEB REQUESTLERI
// -----------------------------------
void handleRoot() {

  server.send(200, "text/html", getHTML());
}

void handleOpen() {

  startOpen();

  server.send(200, "text/html", getHTML());
}

void handleClose() {

  startClose();

  server.send(200, "text/html", getHTML());
}

void handleStop() {

  stopServo("Web arayuzu durdurdu");

  server.send(200, "text/html", getHTML());
}

// -----------------------------------
// SETUP
// -----------------------------------
void setup() {

  Serial.begin(115200);

  Serial.println();
  Serial.println();
  Serial.println("SISTEM BASLIYOR");

  // -------------------------
  // SERVO
  // -------------------------
  servoMotor.attach(SERVO_PIN);

  servoMotor.write(SERVO_STOP_CMD);

  delay(1000);

  // -------------------------
  // WIFI
  // -------------------------
  WiFi.mode(WIFI_STA);

  WiFi.begin(ssid, password);

  Serial.print("WIFI BAGLANIYOR");

  while (WiFi.status() != WL_CONNECTED) {

    delay(500);

    Serial.print(".");
  }

  Serial.println();
  Serial.println("WIFI BAGLANDI");

  Serial.print("IP ADRESI: ");
  Serial.println(WiFi.localIP());

  // -------------------------
  // WEB SERVER
  // -------------------------
  server.on("/", handleRoot);

  server.on("/open", handleOpen);

  server.on("/close", handleClose);

  server.on("/stop", handleStop);

  server.begin();

  Serial.println("WEB SERVER BASLADI");

  Serial.println();
  Serial.println("HAZIR");
}

// -----------------------------------
// LOOP
// -----------------------------------
void loop() {

  server.handleClient();

  controlMovement();

  delay(20);
}
