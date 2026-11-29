#include <Arduino.h>
#include <Debug.h>
#include <NimBLEDevice.h>
#include <TimeManager.h>
#include <FlashAccess.h>
#include "BLE.h"

namespace
{
    constexpr const char* DEVICE_NAME = "ESPWatch";
    constexpr const char* SERVICE_UUID = "ea007e77-c1a1-40e9-b802-fb8b4fa63cce";
    constexpr const char* TIME_UUID = "0a0bc9b6-3333-4f1c-b18a-58b11d03fe0a";

    // reject anything before 2020-01-01
    constexpr int64_t MIN_VALID_EPOCH = 1577836800;

    /**
     * Time characteristic payload (little-endian):
     *   bytes 0-7                     int64  Unix time in seconds (UTC)
     *   bytes 8-9                     int16  current UTC offset in minutes, DST included (optional although stream.py sends it)
     *   byte 10                       uint8  length_wifi_ssid (optional)
     *   byte 11+length_wifi_ssid-1    char[] ssid
     *   byte 11+length_wifi_ssid      uint8  length of wifi pw (optional)
     *   byte 11+length_wifi_ssid+1    char[] pw
     *
     * Local time = UTC + offset
     */
    class TimeCallbacks : public NimBLECharacteristicCallbacks
    {
        void onWrite(NimBLECharacteristic* characteristic, NimBLEConnInfo& connInfo) override
        {
            NimBLEAttValue value = characteristic->getValue();
            if (value.size() < 8)
            {
                #if DEBUG
                Serial.printf("time write: bad length %u\n", value.size());
                #endif
                return;
            }

            size_t offset = 0;
            int64_t epoch;
            memcpy(&epoch, value.data() + offset, sizeof(epoch));
            if (epoch < MIN_VALID_EPOCH)
            {
                #if DEBUG
                Serial.printf("time write: rejected epoch %lld\n", epoch);
                #endif
                return;
            }

            offset += sizeof(epoch);
            if (value.size() >= offset + sizeof(int16_t)) {
                int16_t offsetMinutes;
                memcpy(&offsetMinutes, value.data() + offset, sizeof(offsetMinutes));
                TimeManager::setTime((time_t)epoch, offsetMinutes);
                offset += sizeof(offsetMinutes);
            } else {
                TimeManager::setTime((time_t)epoch);
            }

            DEBUG_PRINT("time set from ");
            DEBUG_PRINTLN(connInfo.getAddress().toString().c_str());

            if (value.size() <= offset) {
              return;
            }

            String ssid;
            String pw;
            uint8_t ssid_len;
            uint8_t pw_len;
            memcpy(&ssid_len, value.data() + offset, sizeof(ssid_len));
            offset += sizeof(ssid_len);
            if (value.size() < offset + ssid_len) {
              #if DEBUG
              Serial.printf("bad ssid len: %d\n", ssid_len);
              #endif
              return;
            }
            ssid = String(value.data() + offset, ssid_len);
            offset += ssid_len;
            if (value.size() <= offset) {
              FlashAccess::saveWiFi(ssid, pw);
              return;
            }

            memcpy(&pw_len, value.data() + offset, sizeof(pw_len));
            offset += sizeof(pw_len);
            if (value.size() < offset + pw_len) {
              #if DEBUG
              Serial.printf("bad pw len: %d\n", pw_len);
              #endif
              return;
            }
            pw = String(value.data() + offset, pw_len);
            offset += pw_len;
            FlashAccess::saveWiFi(ssid, pw);
            if (value.size() > offset) {
              #if DEBUG
              Serial.printf("warning: payload too long (%d > %d)\n", value.size(), offset);
              #endif
            }
        }
    } timeCallbacks;
}

namespace BLE
{
    void setup()
    {
        NimBLEDevice::init(DEVICE_NAME);

        // NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_YESNO);
        // NimBLEDevice::setSecurityAuth(BLE_SM_PAIR_AUTHREQ_BOND | BLE_SM_PAIR_AUTHREQ_MITM | BLE_SM_PAIR_AUTHREQ_SC);

        NimBLEServer* server = NimBLEDevice::createServer();
        server->advertiseOnDisconnect(true);
        NimBLEService* service = server->createService(SERVICE_UUID);

        NimBLECharacteristic* timeChar = service->createCharacteristic(TIME_UUID, NIMBLE_PROPERTY::WRITE);
        timeChar->setCallbacks(&timeCallbacks);

        NimBLEAdvertising* advertising = NimBLEDevice::getAdvertising();
        advertising->setName(DEVICE_NAME);
        advertising->addServiceUUID(service->getUUID());

        advertising->enableScanResponse(false); // this saves battery life at the expense of less data sent
        if (!advertising->start())
        {
            DEBUG_PRINTLN("BLE advertising failed to start");
            return;
        }

        DEBUG_PRINTLN("setup ble server");
    }

    bool isConnected()
    {
        NimBLEServer* server = NimBLEDevice::getServer();
        return server != nullptr && server->getConnectedCount() > 0;
    }
}
