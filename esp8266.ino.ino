#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <ESP8266httpUpdate.h>
#include <WiFiManager.h>

//  HARDWARE

#define MODE_BTN   D3      // GPIO0
#define STATUS_LED D4      // GPIO2 (Onboard)

// WIFI

#define WIFI_COUNT 6

const char* ssids[WIFI_COUNT] = {
  "COFE_D","COFE_8451F","COFE_E",
  "COFE_A","COFE_B","COFE_C"
};

const char* passwords[WIFI_COUNT] = {
  "COFE12345D","12345678","COFE12345E",
  "COFE_12345A","COFE12345B","COFE12345C"
};

// OTA

#define FW_VERSION   "1.0.6"

const char* VERSION_URL =
"https://raw.githubusercontent.com/cofesolution/esp8266-ota/main/version.txt";

const char* FW_BIN_URL =
"https://raw.githubusercontent.com/cofesolution/esp8266-ota/main/firmware.bin";

/* ================= LED TIMING ================= */
#define BLINK_SYSTEM_ALIVE   10000UL
#define BLINK_WIFI_CONN      5000UL
#define BLINK_WIFI_LOST     20000UL
#define BLINK_CONFIG          250UL

//GLOBAL

int mode = 1;
bool lastBtn = HIGH;
bool btnPressed = false;
unsigned long btnTime = 0;

bool inConfigMode = false;

unsigned long ledPrev = 0;
bool ledState = LOW;

// RESET REASON 

void printResetReason() {
  Serial.print("Reset Reason: ");
  rst_info* r = ESP.getResetInfoPtr();

  switch (r->reason) {
    case REASON_DEFAULT_RST: Serial.println("Power ON"); break;
    case REASON_DEEP_SLEEP_AWAKE: Serial.println("Deep Sleep Wake"); break;
    case REASON_EXT_SYS_RST: Serial.println("External Reset"); break;
    case REASON_WDT_RST: Serial.println("Watchdog"); break;
    default: Serial.println("Other"); break;
  }
}

// LED TASK (NON BLOCKING) 

void statusLedTask() {
  unsigned long interval;

  if (inConfigMode)
    interval = BLINK_CONFIG;
  else if (mode == 1 && WiFi.status() != WL_CONNECTED)
    interval = BLINK_WIFI_LOST;
  else if (mode == 1 && WiFi.status() == WL_CONNECTED)
    interval = BLINK_WIFI_CONN;
  else
    interval = BLINK_SYSTEM_ALIVE;

  if (millis() - ledPrev >= interval) {
    ledPrev = millis();
    ledState = !ledState;
    digitalWrite(STATUS_LED, ledState);
  }
}

// WIFI 

void startWiFi() {
  Serial.println("Starting Multi WiFi...");
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.disconnect();

  for (int i = 0; i < WIFI_COUNT; i++) {
    WiFi.begin(ssids[i], passwords[i]);
    if (WiFi.waitForConnectResult() == WL_CONNECTED) {
      Serial.print("Connected to ");
      Serial.println(ssids[i]);
      return;
    }
  }
}

// CONFIG PORTAL 

void startConfigPortal() {
  Serial.println("CONFIG PORTAL STARTED");
  inConfigMode = true;

  WiFiManager wm;
  wm.setConfigPortalTimeout(120);
  wm.autoConnect("COFE-SETUP", "12345678");

  Serial.println("CONFIG PORTAL CLOSED");
  inConfigMode = false;
  startWiFi();
}

// OTA 

void checkOTA() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi not connected, OTA skipped");
    return;
  }

  Serial.print("Current FW: ");
  Serial.println(FW_VERSION);

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  http.begin(client, VERSION_URL);

  int httpCode = http.GET();
  Serial.print("HTTP code: ");
  Serial.println(httpCode);

  if (httpCode != 200) {
    Serial.println("Version check failed");
    http.end();
    return;
  }

  String remoteVersion = http.getString();
  remoteVersion.trim();
  http.end();

  Serial.print("Remote FW: ");
  Serial.println(remoteVersion);

  if (remoteVersion != FW_VERSION) {
    Serial.println("New firmware found, starting OTA...");
    ESPhttpUpdate.update(client, FW_BIN_URL, FW_VERSION);
  } else {
    Serial.println("Firmware already latest");
  }
}
// SETUP 

void setup() {
  Serial.begin(115200);

  pinMode(MODE_BTN, INPUT_PULLUP);
  pinMode(STATUS_LED, OUTPUT);
  digitalWrite(STATUS_LED, LOW);

  Serial.println("\nESP8266 BOOTED");
  printResetReason();

  if (digitalRead(MODE_BTN) == LOW) {
    startConfigPortal();
  }

  startWiFi();
  checkOTA();
}

// LOOP 

void loop() {

  statusLedTask();

  bool btn = digitalRead(MODE_BTN);

  if (lastBtn == HIGH && btn == LOW) {
    btnTime = millis();
    btnPressed = true;
  }

  if (lastBtn == LOW && btn == HIGH && btnPressed) {
    btnPressed = false;
    unsigned long t = millis() - btnTime;

    if (t >= 1000) {
      startConfigPortal();
    } else {
      mode++;
      if (mode > 4) mode = 1;

      Serial.print("MODE = ");
      Serial.println(mode);

      if (mode == 1) {
        Serial.println("WiFi ON");
        startWiFi();
      }
      else if (mode == 2) {
        Serial.println("WiFi OFF");
        WiFi.disconnect();
        WiFi.mode(WIFI_OFF);
      }
      else if (mode == 3) {
        Serial.println("Light Sleep Enabled");
        WiFi.setSleep(true);
      }
      else if (mode == 4) {
        Serial.println("Deep Sleep 30s");
        digitalWrite(STATUS_LED, LOW);
        delay(100);
        ESP.deepSleep(30e6);
      }
    }
  }

  lastBtn = btn;
}