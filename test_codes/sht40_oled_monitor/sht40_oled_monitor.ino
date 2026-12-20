#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_SHT4x.h>

#define SDA_PIN 21
#define SCL_PIN 22

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
Adafruit_SHT4x sht4;

uint8_t oledAddr = 0x3C;

// Scan the I2C bus and print what is found
void scanI2C() {
  Serial.println("Scanning I2C...");
  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.print("Found device at 0x");
      Serial.println(addr, HEX);
      if (addr == 0x3C || addr == 0x3D) oledAddr = addr;
    }
  }
}

void halt() {
  while (1) delay(10);
}

void setup() {
  Serial.begin(115200);
  delay(500);

  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setClock(100000);   // 100 kHz is safest for jumper wires

  scanI2C();

  // Start OLED
  if (!display.begin(SSD1306_SWITCHCAPVCC, oledAddr)) {
    Serial.println("OLED not detected!");
    halt();
  }

  // Start SHT4x
  if (!sht4.begin(&Wire)) {
    Serial.println("SHT4x not detected!");
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);
    display.setCursor(0, 20);
    display.println("Sensor Error!");
    display.display();
    halt();
  }

  sht4.setPrecision(SHT4X_HIGH_PRECISION);
  sht4.setHeater(SHT4X_NO_HEATER);

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(2);
  display.setCursor(10, 20);
  display.println("READY!");
  display.display();

  delay(1500);
}

void loop() {
  sensors_event_t humidity, temperature;

  if (!sht4.getEvent(&humidity, &temperature)) {
    Serial.println("Sensor read failed!");
    delay(1000);
    return;
  }

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  display.setTextSize(1);
  display.setCursor(15, 0);
  display.println("SYNC5 MONITOR");

  display.drawLine(0, 12, 127, 12, SSD1306_WHITE);

  display.setCursor(0, 20);
  display.println("Temperature:");

  display.setTextSize(2);
  display.setCursor(0, 32);
  display.print(temperature.temperature, 1);
  display.print(" C");

  display.setTextSize(1);
  display.setCursor(0, 55);
  display.print("Humidity: ");
  display.print(humidity.relative_humidity, 1);
  display.print("%");

  display.display();

  Serial.print("Temperature: ");
  Serial.print(temperature.temperature);
  Serial.println(" C");

  Serial.print("Humidity: ");
  Serial.print(humidity.relative_humidity);
  Serial.println(" %");

  delay(2000);
}
