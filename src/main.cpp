#include <Wire.h>
#include <Arduino.h>
#include <esp_sleep.h>
#include <BLE.h>
#include <Debug.h>
#include <FlashAccess.h>
#include <Sensors.h>
#include <TimeManager.h>
#include <TOTP/Sites.h>
#include <UI.h>

void i2cBusClear(int sda, int scl) {
    digitalWrite(scl, HIGH);             // preset levels so switching to output doesn't glitch low
    digitalWrite(sda, HIGH);
    pinMode(sda, INPUT_PULLUP);
    pinMode(scl, OUTPUT_OPEN_DRAIN);
   
    for (int i = 0; i < 9 && !digitalRead(sda); i++) {
      digitalWrite(scl, LOW);  delayMicroseconds(5);
      digitalWrite(scl, HIGH); delayMicroseconds(5);
    }
    pinMode(sda, OUTPUT_OPEN_DRAIN);
    digitalWrite(sda, LOW);  delayMicroseconds(5);   // START (SCL is high)
    digitalWrite(sda, HIGH); delayMicroseconds(5);   // STOP
  }

void setup() {
  #if DEBUG
    Serial.begin(115200);
    delay(1000);
  #endif

  i2cBusClear(TP_SDA, TP_SCL);
  // 2. Initialize the I2C bus on the correct pins (moving it away from TFT_DC on Pin 9)
  if (!Wire.begin(TP_SDA, TP_SCL)) {
    DEBUG_PRINTLN("i2c init failed");
  }

  Sensors::setup();

  FlashAccess::setup(); // opens NVS; must run before anything reads or saves settings
  // Depends on flash
  Sites::setup();

  // Depends on Sites
  UI::setup();

  // todo: write some attempting to sync message to screen
  // depends on FlashAccess
  TimeManager::setup();

  // BLE stays off until the user turns on sync mode in Settings
}

void loop() {
  Sensors::tick();

  if (Sites::drainSiteJobs()) {
    UI::onSitesChanged();
  }

  UI::tick();

  // stay awake while the BLE radio is on (sync view)
  if (!UI::allowsSleep()) {
    return;
  }

  Serial.flush();                                    // finish debug output before sleeping
  // wake when the screen next needs a redraw; touch and sensor GPIO
  // wakeups are enabled in Touch::setup and Sensors::setup
  esp_sleep_enable_timer_wakeup(UI::microsUntilNextUpdate());
  esp_light_sleep_start();
}
