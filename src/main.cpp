#include <Wire.h>
#include <Arduino.h>
#include <Accel.h>
#include <BLE.h>
#include <Debug.h>
#include <Screen.h>
#include <Touch.h>
#include <Sites.h>
#include <UI.h>
#include <Heart.h>
#include <TimeManager.h>
#include <Transmit.h>
#include <BatteryMonitor.h>
#include <FlashAccess.h>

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

  if (Accel::setup()) {
    DEBUG_PRINTLN("setup fifo");
    pinMode(41, INPUT);
    gpio_wakeup_enable(GPIO_NUM_41, GPIO_INTR_HIGH_LEVEL);
    esp_sleep_enable_gpio_wakeup();
  }

  if (Screen::setup()) {
    DEBUG_PRINTLN("Screen is ready");
  }

  if (Touch::setup()) {
    DEBUG_PRINTLN("Touch is ready");
  }
  
  FlashAccess::setup(); // opens NVS; must run before anything reads or saves settings
  Sites::setup();

  // todo: write attempting to sync message to screen
  TimeManager::setup();
  BLE::setup();

  // if (BatteryMonitor::setup(6)) {
  //   DEBUG_PRINTLN("BatteryMonitor is ready");
  // }

  if (Heart::setup()) {
    DEBUG_PRINTLN("heart ok");
    // MAX30102 INT is active-low: needs pull-up to keep it high normally
    pinMode(42, INPUT_PULLUP);
    gpio_wakeup_enable(GPIO_NUM_42, GPIO_INTR_LOW_LEVEL);
    esp_sleep_enable_gpio_wakeup();
  }

  UI::setup();
}

void loop() {
  Accel::drainFIFO();
  Heart::drainFIFO(); // todo: wire particle sensor interrupt

  if (Sites::drainSiteJobs()) UI::onSitesChanged();

  Touch::Event event;
  while (Touch::poll(event)) UI::handleTouch(event);

  UI::tick();

  // light sleep stops the BLE controller and drops the link (and any write in progress),
  // so stay awake while a central is connected; delay() still lets the NimBLE task run
  if (BLE::isConnected()) {
    delay(20);
    return;
  }

  Serial.flush();                                    // finish debug output before sleeping
  // wake when the screen next needs a redraw
  // if (TimeManager::isTimeSet()) {
  //  esp_sleep_enable_timer_wakeup(UI::microsUntilNextUpdate());
  //  esp_light_sleep_start();
  // }
}
