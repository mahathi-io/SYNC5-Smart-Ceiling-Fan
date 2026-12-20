#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_SHT4x.h>
#include <ESP32Servo.h>

#define SDA_PIN  21
#define SCL_PIN  22
#define ESC_PIN  18

Adafruit_SSD1306 display(128, 64, &Wire, -1);
uint8_t oledAddr = 0;
Adafruit_SHT4x sht4;
Servo esc;

// Pulse widths in microseconds
const int ESC_ATTACH_MIN = 800;
const int ESC_ATTACH_MAX = 2000;
const int ESC_STOP       = 900;   // try 800 if it won't arm
const int ESC_MIN_RUN    = 1150;
const int ESC_MAX_RUN    = 1800;
const int RAMP_STEP      = 10;

const float TEMP_OFF  = 25.0;
const float TEMP_ON   = 27.0;
const float TEMP_FULL = 40.0;

const int FAILSAFE_PULSE = 1400;

bool running = false;
int currentPulse = ESC_STOP;
int targetPulse  = ESC_STOP;

int calculateTargetPulse(float t) {
  if (running && t < TEMP_OFF) running = false;
  if (!running && t >= TEMP_ON) running = true;
  if (!running) return ESC_STOP;
  if (t >= TEMP_FULL) return ESC_MAX_RUN;
  float p = ESC_MIN_RUN + (t - TEMP_ON) * (ESC_MAX_RUN - ESC_MIN_RUN) / (TEMP_FULL - TEMP_ON);
  return constrain((int)p, ESC_MIN_RUN, ESC_MAX_RUN);
}

void rampEsc() {
  if (currentPulse < targetPulse) {
    currentPulse += RAMP_STEP;
    if (currentPulse > targetPulse) currentPulse = targetPulse;
  } else if (currentPulse > targetPulse) {
    currentPulse -= RAMP_STEP;
    if (currentPulse < targetPulse) currentPulse = targetPulse;
  }
  if (currentPulse > ESC_STOP && currentPulse < ESC_MIN_RUN && targetPulse >= ESC_MIN_RUN) {
    currentPulse = ESC_MIN_RUN;
  }
  esc.writeMicroseconds(currentPulse);
}

int throttlePercent() {
  if (currentPulse < ESC_MIN_RUN) return 0;
  return constrain(map(currentPulse, ESC_MIN_RUN, 2000, 0, 100), 0, 100);
}

void showReadings(float temp, float hum) {
  if (oledAddr == 0) return;
  int pct = throttlePercent();

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print("Temp: ");
  display.setTextSize(2);
  display.print(temp, 1);
  display.setTextSize(1);
  display.print(" C");

  display.setCursor(0, 24);
  display.print("Hum : ");
  display.setTextSize(2);
  display.print(hum, 1);
  display.setTextSize(1);
  display.print(" %");

  display.setCursor(0, 50);
  display.print("Mtr:");
  display.print(pct);
  display.print("%");
  display.drawRect(50, 48, 78, 12, SSD1306_WHITE);
  display.fillRect(52, 50, map(pct, 0, 100, 0, 74), 8, SSD1306_WHITE);

  display.display();
}

void showMessage(const char* l1, const char* l2) {
  if (oledAddr == 0) return;
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 20);
  display.println(l1);
  display.println(l2);
  display.display();
}

void setup() {
  Serial.begin(115200);
  delay(500);

  ESP32PWM::allocateTimer(0);
  esc.setPeriodHertz(50);
  esc.attach(ESC_PIN, ESC_ATTACH_MIN, ESC_ATTACH_MAX);
  esc.writeMicroseconds(ESC_STOP);

  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setClock(100000);

  for (uint8_t a = 0x3C; a <= 0x3D; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) { oledAddr = a; break; }
  }
  if (oledAddr != 0 && display.begin(SSD1306_SWITCHCAPVCC, oledAddr)) {
    Serial.println("OLED OK");
  } else {
    oledAddr = 0;
    Serial.println("OLED not found - running without display");
  }

  showMessage("Arming ESC...", "Connect battery now");
  Serial.print("Arming ESC at ");
  Serial.print(ESC_STOP);
  Serial.println(" us. Connect the battery now.");
  delay(5000);

  if (!sht4.begin(&Wire)) {
    Serial.println("SHT4x not detected! Motor stays STOPPED.");
    showMessage("SHT4x not detected!", "Motor stopped");
    while (1) {
      esc.writeMicroseconds(ESC_STOP);
      delay(100);
    }
  }
  sht4.setPrecision(SHT4X_HIGH_PRECISION);
  sht4.setHeater(SHT4X_NO_HEATER);

  Serial.println("System ready");
}

void loop() {
  static unsigned long lastRead = 0;
  static unsigned long lastRamp = 0;

  if (millis() - lastRead >= 1000) {
    lastRead = millis();

    sensors_event_t humidity, temp;
    if (!sht4.getEvent(&humidity, &temp)) {
      Serial.println("Sensor read failed - failsafe speed");
      showMessage("Sensor error!", "Failsafe speed");
      targetPulse = FAILSAFE_PULSE;
    } else {
      float t = temp.temperature;
      float h = humidity.relative_humidity;
      targetPulse = calculateTargetPulse(t);

      Serial.print("Temp: ");
      Serial.print(t, 1);
      Serial.print(" C  Hum: ");
      Serial.print(h, 1);
      Serial.print(" %  Target: ");
      Serial.print(targetPulse);
      Serial.print(" us  Now: ");
      Serial.print(currentPulse);
      Serial.println(" us");

      showReadings(t, h);
    }
  }

  if (millis() - lastRamp >= 50) {
    lastRamp = millis();
    rampEsc();
  }
}
