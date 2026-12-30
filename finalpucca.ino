
#define BLYNK_TEMPLATE_ID "TMPL3_L9FP0ey"
#define BLYNK_TEMPLATE_NAME "IV GUARD"
#define BLYNK_AUTH_TOKEN "pNAMHTbvBSsGFh_iIxAkRMnCs0XKWKeu"

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include "HX711.h"
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// WiFi credentials
char ssid[] = "OnePlus 9 5G";
char pass[] = "123456789";

// HX711 pins
#define DT 19
#define SCK 18

// OLED pins
#define OLED_SDA 21
#define OLED_SCL 22

// Output pins
#define RED_LED 26
#define GREEN_LED 27
#define BUZZER 25

// OLED configuration
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

Adafruit_SSD1306 display(
  SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1
);

HX711 scale;
BlynkTimer timer;

// Preliminary calibration factor
float calibrationFactor = 400.0;

// Enter the measured empty bottle weight later.
// Keep at zero until you measure it.
float emptyBottleWeight = 0.0;

// Alert threshold
const float LOW_LIMIT = 20.0;

// Measurements
float currentWeight = 0;
float fullBottleWeight = 0;
float remainingPercentage = 0;

int systemStatus = 0;

bool sensorReady = false;

// ---------------- DISPLAY ----------------

void showMessage(String message) {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 20);
  display.println(message);
  display.display();
}

// ---------------- SENSOR AND BLYNK UPDATE ----------------

void updateSystem() {

  if (!scale.is_ready()) {
    Serial.println("ERROR: HX711 NOT READY!");
    return;
  }

  currentWeight = scale.get_units(10);

  // Calculate remaining fluid percentage
  float initialFluidWeight =
      fullBottleWeight - emptyBottleWeight;

  float remainingFluidWeight =
      currentWeight - emptyBottleWeight;

  if (initialFluidWeight > 0) {
    remainingPercentage =
      (remainingFluidWeight / initialFluidWeight) * 100.0;
  } else {
    remainingPercentage = 0;
  }

  remainingPercentage =
      constrain(remainingPercentage, 0.0, 100.0);

  // Low-fluid alert
  if (remainingPercentage <= LOW_LIMIT) {

    systemStatus = 1;

    digitalWrite(GREEN_LED, LOW);
    digitalWrite(RED_LED, HIGH);
    digitalWrite(BUZZER, HIGH);

  } else {

    systemStatus = 0;

    digitalWrite(GREEN_LED, HIGH);
    digitalWrite(RED_LED, LOW);
    digitalWrite(BUZZER, LOW);
  }

  // Serial Monitor
  Serial.print("Weight: ");
  Serial.print(currentWeight, 1);
  Serial.print(" g | Remaining: ");
  Serial.print(remainingPercentage, 1);
  Serial.print("% | Status: ");

  Serial.println(
    systemStatus == 1 ? "LOW FLUID" : "NORMAL"
  );

  // OLED display
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println("IV GUARD SYSTEM");

  display.drawLine(0, 12, 128, 12, SSD1306_WHITE);

  display.setCursor(0, 20);
  display.print("Weight: ");
  display.print(currentWeight, 1);
  display.println(" g");

  display.setCursor(0, 35);
  display.print("Remaining: ");
  display.print(remainingPercentage, 1);
  display.println("%");

  display.setCursor(0, 51);

  if (systemStatus == 1) {
    display.println("LOW FLUID ALERT!");
  } else {
    display.println("Status: NORMAL");
  }

  display.display();

  // Send data to Blynk
  if (Blynk.connected()) {
    Blynk.virtualWrite(V0, currentWeight);
    Blynk.virtualWrite(V1, remainingPercentage);
    Blynk.virtualWrite(V2, systemStatus);
  }
}

// ---------------- BLYNK RECONNECTION ----------------

void reconnectBlynk() {

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi disconnected!");
    return;
  }

  if (!Blynk.connected()) {
    Serial.println("Reconnecting to Blynk...");
    Blynk.connect(1000);
  }
}

// ---------------- SETUP ----------------

void setup() {

  Serial.begin(115200);

  pinMode(RED_LED, OUTPUT);
  pinMode(GREEN_LED, OUTPUT);
  pinMode(BUZZER, OUTPUT);

  digitalWrite(RED_LED, LOW);
  digitalWrite(GREEN_LED, LOW);
  digitalWrite(BUZZER, LOW);

  // Start OLED
  Wire.begin(OLED_SDA, OLED_SCL);

  if (!display.begin(
    SSD1306_SWITCHCAPVCC, 0x3C
  )) {
    Serial.println("OLED NOT FOUND!");
    while (true);
  }

  showMessage("IV GUARD STARTING");

  // Start HX711
  scale.begin(DT, SCK);
  scale.set_scale(calibrationFactor);

  Serial.println();
  Serial.println("===== IV GUARD SYSTEM =====");

  if (!scale.is_ready()) {
    Serial.println("HX711 NOT DETECTED!");
    showMessage("HX711 ERROR!");
    while (true);
  }

  Serial.println("HX711 CONNECTED!");

  // Tare with empty platform
  Serial.println("Keep platform EMPTY...");
  showMessage("Keep platform empty");

  delay(5000);

  scale.tare(30);

  Serial.println("TARE COMPLETED!");

  // Capture full bottle weight
  Serial.println("Place FULL bottle now!");

  showMessage("Place FULL bottle");

  delay(8000);

  fullBottleWeight = scale.get_units(30);

  Serial.print("Full bottle weight: ");
  Serial.print(fullBottleWeight, 1);
  Serial.println(" g");

  if (fullBottleWeight <= 0) {
    Serial.println("INVALID WEIGHT!");
    showMessage("Check load cell");
    while (true);
  }

  // WiFi connection
  Serial.println("Connecting to WiFi...");

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, pass);

  int attempts = 0;

  while (
    WiFi.status() != WL_CONNECTED &&
    attempts < 30
  ) {
    delay(500);
    Serial.print(".");
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {

    Serial.println();
    Serial.println("WIFI CONNECTED!");

    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());

    // Blynk connection
    Serial.println("Connecting to Blynk...");

    Blynk.config(BLYNK_AUTH_TOKEN);

    if (Blynk.connect(10000)) {
      Serial.println("BLYNK CONNECTED!");
    } else {
      Serial.println("BLYNK CONNECTION FAILED!");
    }

  } else {

    Serial.println();
    Serial.println("WIFI CONNECTION FAILED!");
  }

  // Start periodic tasks
  timer.setInterval(1000L, updateSystem);
  timer.setInterval(5000L, reconnectBlynk);

  sensorReady = true;

  Serial.println("===========================");
  Serial.println("IV GUARD INITIALIZED!");
}

// ---------------- MAIN LOOP ----------------

void loop() {

  if (WiFi.status() == WL_CONNECTED) {
    Blynk.run();
  }

  timer.run();
}
