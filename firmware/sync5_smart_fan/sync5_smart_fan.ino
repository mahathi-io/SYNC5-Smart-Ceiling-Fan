/*
  SYNC5 ATOMQUEST'26 - Temperature-automated BLDC fan
  ONE sketch for BOTH nodes.
  ESP32-C3 = WALL REMOTE
  ESP32 Classic = FAN CONTROLLER
*/

#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>

#if CONFIG_IDF_TARGET_ESP32C3
  #define ROLE_REMOTE 1
  #include <Wire.h>
  #include <esp_sleep.h>
  #include <Adafruit_GFX.h>
  #include <Adafruit_SSD1306.h>
  #include <Adafruit_SHT4x.h>
  #include "driver/gpio.h"
#else
  #define ROLE_REMOTE 0
  #include <IRremote.hpp>
#endif

// SHARED SETTINGS

uint8_t CONTROLLER_MAC[6] = {0x24, 0x6F, 0x28, 0x00, 0x00, 0x01};
uint8_t REMOTE_MAC[6]     = {0x34, 0x85, 0x18, 0x00, 0x00, 0x01};

const char PMK_KEY[17] = "SYNC5-PMK-00001!";
const char LMK_KEY[17] = "SYNC5-LMK-00001!";

#define ESPNOW_CHANNEL 1
#define PKT_MAGIC 0x5C

struct __attribute__((packed)) Packet {
  uint8_t magic;
  uint8_t flags;
  int16_t temp_x100;
  uint16_t hum_x100;
  uint8_t targetPct;
  uint16_t vbat_mv;
  uint32_t seq;
};

// REMOTE NODE

#if ROLE_REMOTE

#define SLEEP_MINUTES 45ULL
#define DISPLAY_MS 10000UL

#define PIN_SDA 8
#define PIN_SCL 9
#define PIN_BTN 4
#define PIN_OLED_PWR 10
#define PIN_VBAT 1

#define T_MIN_C 24.0f
#define T_MAX_C 32.0f
#define SPEED_MIN_PCT 20
#define SPEED_MAX_PCT 100

RTC_DATA_ATTR uint32_t seqCounter = 0;

Adafruit_SSD1306 display(128, 64, &Wire, -1);
Adafruit_SHT4x sht4;

float lastT = NAN, lastH = NAN;
uint8_t lastPct = 0;
uint16_t lastVbat = 0;

uint8_t tempToSpeed(float t, float h) {
  if (h > 60.0f)
    t += constrain((h - 60.0f) / 40.0f * 1.5f, 0.0f, 1.5f);

  float f = constrain((t - T_MIN_C) /
                      (T_MAX_C - T_MIN_C), 0.0f, 1.0f);

  return (uint8_t)(SPEED_MIN_PCT +
         f * (SPEED_MAX_PCT - SPEED_MIN_PCT) + 0.5f);
}

uint16_t readBatteryMv() {
  analogReadResolution(12);
  uint32_t sum = 0;

  for (int i = 0; i < 8; i++)
    sum += analogReadMilliVolts(PIN_VBAT);

  return (sum / 8) * 2;
}

bool readSensor() {
  if (!sht4.begin()) return false;

  sht4.setPrecision(SHT4X_HIGH_PRECISION);
  sht4.setHeater(SHT4X_NO_HEATER);

  sensors_event_t hum, temp;
  sht4.getEvent(&hum, &temp);

  if (hum.relative_humidity > 95.0f) {
    sht4.setHeater(SHT4X_LOW_HEATER_100MS);
    sht4.getEvent(&hum, &temp);

    sht4.setHeater(SHT4X_NO_HEATER);
    delay(3000);

    sht4.getEvent(&hum, &temp);
  }

  lastT = temp.temperature;
  lastH = constrain(hum.relative_humidity, 0.0f, 100.0f);
  lastPct = tempToSpeed(lastT, lastH);
  lastVbat = readBatteryMv();

  return true;
}

bool sendPacket(bool fromButton) {
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();

  esp_wifi_set_channel(ESPNOW_CHANNEL, WIFI_SECOND_CHAN_NONE);

  if (esp_now_init() != ESP_OK) return false;

  esp_now_set_pmk((const uint8_t *)PMK_KEY);

  esp_now_peer_info_t peer = {};

  memcpy(peer.peer_addr, CONTROLLER_MAC, 6);

  peer.channel = ESPNOW_CHANNEL;
  peer.ifidx = WIFI_IF_STA;
  peer.encrypt = true;

  memcpy(peer.lmk, LMK_KEY, 16);

  if (esp_now_add_peer(&peer) != ESP_OK) {
    esp_now_deinit();
    return false;
  }

  Packet p;

  p.magic = PKT_MAGIC;
  p.flags = fromButton ? 1 : 0;
  p.temp_x100 = (int16_t)lroundf(lastT * 100.0f);
  p.hum_x100 = (uint16_t)lroundf(lastH * 100.0f);
  p.targetPct = lastPct;
  p.vbat_mv = lastVbat;
  p.seq = ++seqCounter;

  esp_err_t r = ESP_FAIL;

  for (int i = 0; i < 3; i++) {
    r = esp_now_send(CONTROLLER_MAC,
                     (uint8_t *)&p, sizeof(p));
    delay(25);
  }

  esp_now_deinit();
  WiFi.mode(WIFI_OFF);

  return r == ESP_OK;
}

void oledOn() {
  pinMode(PIN_OLED_PWR, OUTPUT);
  digitalWrite(PIN_OLED_PWR, HIGH);

  delay(50);

  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(400000);

  display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
}

void oledOff() {
  display.ssd1306_command(SSD1306_DISPLAYOFF);

  digitalWrite(PIN_OLED_PWR, LOW);

  Wire.end();

  pinMode(PIN_SDA, INPUT);
  pinMode(PIN_SCL, INPUT);
}

void drawScreen(bool sentOk) {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  display.setTextSize(3);
  display.setCursor(0, 0);
  display.printf("%.1f", lastT);

  display.setTextSize(1);
  display.setCursor(88, 4);
  display.print("C");

  display.setTextSize(2);
  display.setCursor(0, 30);
  display.printf("RH %.0f%%", lastH);

  display.setTextSize(1);
  display.setCursor(0, 52);
  display.printf("Fan %u%%", lastPct);

  display.setCursor(56, 52);
  display.printf("%.2fV", lastVbat / 1000.0f);

  display.setCursor(104, 52);
  display.print(sentOk ? "TX" : "--");

  display.display();
}

void goToSleep() {
  oledOff();

  gpio_hold_en((gpio_num_t)PIN_OLED_PWR);
  gpio_deep_sleep_hold_en();

  esp_sleep_enable_timer_wakeup(
      SLEEP_MINUTES * 60ULL * 1000000ULL);

  esp_deep_sleep_enable_gpio_wakeup(
      1ULL << PIN_BTN, ESP_GPIO_WAKEUP_GPIO_LOW);

  esp_deep_sleep_start();
}

bool buttonPressed() {
  if (digitalRead(PIN_BTN) == LOW) {
    delay(30);
    return digitalRead(PIN_BTN) == LOW;
  }

  return false;
}

void setup() {
  gpio_hold_dis((gpio_num_t)PIN_OLED_PWR);
  gpio_deep_sleep_hold_dis();

  pinMode(PIN_BTN, INPUT);
  setCpuFrequencyMhz(80);

  bool buttonWake =
      (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_GPIO);

  Wire.begin(PIN_SDA, PIN_SCL);

  bool ok = readSensor();

  if (!ok) {
    lastT = NAN;
    lastH = NAN;
    lastPct = SPEED_MIN_PCT;
  }

  bool sent = false;

  if (ok)
    sent = sendPacket(buttonWake);

  if (!buttonWake)
    goToSleep();

  oledOn();
  drawScreen(sent);

  uint32_t t0 = millis();

  while (millis() - t0 < DISPLAY_MS) {

    if (buttonPressed()) {

      Wire.begin(PIN_SDA, PIN_SCL);

      if (readSensor())
        sent = sendPacket(true);

      oledOn();
      drawScreen(sent);

      t0 = millis();

      while (digitalRead(PIN_BTN) == LOW)
        delay(10);
    }

    delay(20);
  }

  goToSleep();
}

void loop() {}

// FAN CONTROLLER NODE

#else

#define PIN_PWM 25
#define PIN_RELAY 26
#define PIN_IR 27
#define PIN_LED 2

#define PWM_FREQ_HZ 20000
#define PWM_BITS 10
#define PWM_MAX ((1 << PWM_BITS) - 1)
#define PWM_INVERT false

#define MIN_RUN_PCT 20
#define FALLBACK_PCT 50

#define LINK_TIMEOUT_MS (95UL * 60UL * 1000UL)
#define RAMP_STEP_MS 250UL
#define MANUAL_STEP_PCT 10

#define IR_CMD_UP 0x18
#define IR_CMD_DOWN 0x52
#define IR_CMD_POWER 0x45
#define IR_CMD_AUTO 0x47

volatile bool pktReady = false;
volatile Packet pktBuf;

bool autoMode = true;

uint8_t autoTarget = FALLBACK_PCT;
uint8_t manualPct = 0;
uint8_t currentPct = 0;

uint32_t lastRxMs = 0;
uint32_t lastSeq = 0;
bool everRx = false;

uint32_t lastRampMs = 0;

void applyPwm(uint8_t pct) {
  uint32_t duty = 0;

  if (pct > 0) {
    uint8_t eff = max<uint8_t>(pct, MIN_RUN_PCT);
    duty = (uint32_t)eff * PWM_MAX / 100;
  }

  if (PWM_INVERT)
    duty = PWM_MAX - duty;

  ledcWrite(PIN_PWM, duty);
}

void onRecv(const esp_now_recv_info_t *info,
            const uint8_t *data, int len) {

  if (len != (int)sizeof(Packet))
    return;

  const Packet *p = (const Packet *)data;

  if (p->magic != PKT_MAGIC)
    return;

  memcpy((void *)&pktBuf, p, sizeof(Packet));

  pktReady = true;
}

void setupEspNow() {
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();

  esp_wifi_set_channel(ESPNOW_CHANNEL,
                       WIFI_SECOND_CHAN_NONE);

  Serial.print("This controller MAC: ");
  Serial.println(WiFi.macAddress());

  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW init failed");
    return;
  }

  esp_now_set_pmk((const uint8_t *)PMK_KEY);

  esp_now_peer_info_t peer = {};

  memcpy(peer.peer_addr, REMOTE_MAC, 6);

  peer.channel = ESPNOW_CHANNEL;
  peer.ifidx = WIFI_IF_STA;
  peer.encrypt = true;

  memcpy(peer.lmk, LMK_KEY, 16);

  if (esp_now_add_peer(&peer) != ESP_OK)
    Serial.println("Add peer failed");

  esp_now_register_recv_cb(onRecv);
}

void handlePacket() {
  if (!pktReady)
    return;

  Packet p;

  noInterrupts();

  memcpy(&p, (const void *)&pktBuf, sizeof(Packet));

  pktReady = false;

  interrupts();

  if (everRx && p.seq == lastSeq)
    return;

  lastSeq = p.seq;
  everRx = true;
  lastRxMs = millis();

  autoTarget = constrain(p.targetPct, 0, 100);

  Serial.printf(
      "RX seq=%lu T=%.2fC RH=%.1f%% target=%u%% vbat=%umV%s\n",
      (unsigned long)p.seq,
      p.temp_x100 / 100.0f,
      p.hum_x100 / 100.0f,
      autoTarget,
      p.vbat_mv,
      (p.flags & 1) ? " [button]" : "");
}

void handleIR() {
  if (!IrReceiver.decode())
    return;

  bool repeat =
      IrReceiver.decodedIRData.flags & IRDATA_FLAGS_IS_REPEAT;

  uint16_t cmd = IrReceiver.decodedIRData.command;

  if (!repeat) {

    Serial.printf("IR cmd=0x%02X\n", cmd);

    switch (cmd) {

      case IR_CMD_UP:
        if (autoMode) {
          manualPct = currentPct;
          autoMode = false;
        }

        manualPct = min<int>(100,
                             manualPct + MANUAL_STEP_PCT);
        break;

      case IR_CMD_DOWN:
        if (autoMode) {
          manualPct = currentPct;
          autoMode = false;
        }

        manualPct = max<int>(0,
                             (int)manualPct - MANUAL_STEP_PCT);
        break;

      case IR_CMD_POWER:
        if (autoMode || manualPct > 0) {
          autoMode = false;
          manualPct = 0;
        } else {
          manualPct = 50;
        }
        break;

      case IR_CMD_AUTO:
        autoMode = true;
        break;
    }
  }

  IrReceiver.resume();
}

void rampStep() {
  if (millis() - lastRampMs < RAMP_STEP_MS)
    return;

  lastRampMs = millis();

  uint8_t target;

  if (!autoMode)
    target = manualPct;

  else if (!everRx ||
           millis() - lastRxMs > LINK_TIMEOUT_MS)
    target = FALLBACK_PCT;

  else
    target = autoTarget;

  if (currentPct < target)
    currentPct++;

  else if (currentPct > target)
    currentPct--;

  applyPwm(currentPct);

  digitalWrite(PIN_LED, currentPct > 0);
}

void setup() {
  Serial.begin(115200);

  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_RELAY, OUTPUT);

  digitalWrite(PIN_RELAY, LOW);

  ledcAttach(PIN_PWM, PWM_FREQ_HZ, PWM_BITS);

  applyPwm(0);

  setupEspNow();

  IrReceiver.begin(PIN_IR, DISABLE_LED_FEEDBACK);

  delay(300);

  digitalWrite(PIN_RELAY, HIGH);

  Serial.println("SYNC5 fan controller ready");
}

void loop() {
  handlePacket();
  handleIR();
  rampStep();
}

#endif
