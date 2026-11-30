#include <Arduino.h>
#include <Debug.h>
#include <esp_sleep.h>
#include <Sensors.h>
#include <Sensors/Accel.h>
#include <Sensors/Heart.h>

namespace Sensors
{
    void setup()
    {
        if (Accel::setup())
        {
            DEBUG_PRINTLN("setup fifo");
            pinMode(41, INPUT);
            gpio_wakeup_enable(GPIO_NUM_41, GPIO_INTR_HIGH_LEVEL);
            esp_sleep_enable_gpio_wakeup();
        }

        if (Heart::setup())
        {
            DEBUG_PRINTLN("heart ok");
            // MAX30102 INT is active-low: needs pull-up to keep it high normally
            pinMode(42, INPUT_PULLUP);
            gpio_wakeup_enable(GPIO_NUM_42, GPIO_INTR_LOW_LEVEL);
            esp_sleep_enable_gpio_wakeup();
        }
    }

    void tick()
    {
        Accel::drainFIFO();
        Heart::drainFIFO();
    }
}
