#include <Wire.h>

#define SDA_PIN 21
#define SCL_PIN 22

void setup() {
  Serial.begin(115200);
  delay(500);

  // Test the lines with only internal pull-ups, I2C not started yet
  pinMode(SDA_PIN, INPUT_PULLUP);
  pinMode(SCL_PIN, INPUT_PULLUP);
  delay(10);
  Serial.print("SDA idle level: "); Serial.println(digitalRead(SDA_PIN));
  Serial.print("SCL idle level: "); Serial.println(digitalRead(SCL_PIN));
  Serial.println("(both should be 1)");

  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setClock(100000);

  int count = 0;
  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.print("Found device at 0x"); Serial.println(addr, HEX);
      count++;
    }
  }
  Serial.print("Devices found: "); Serial.println(count);
  if (count > 5) Serial.println("Too many devices: the bus is shorted or SDA/SCL are stuck.");
}

void loop() {} 

