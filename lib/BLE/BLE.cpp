#include <Arduino.h>
#include <atomic>
#include <Debug.h>
#include <NimBLEDevice.h>
#include <TimeManager.h>
#include <FlashAccess.h>
#include <TOTP/Sites.h>
#include "BLE.h"

namespace
{
    constexpr const char* DEVICE_NAME = "ESPWatch";
    constexpr const char* SERVICE_UUID = "ea007e77-c1a1-40e9-b802-fb8b4fa63cce";
    constexpr const char* TIME_UUID = "0a0bc9b6-3333-4f1c-b18a-58b11d03fe0a";
    constexpr const char* TOTP_UUID = "e67437ef-ceb7-4204-a4fd-db52d450b3d8";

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


    class TOTPCallbacks: public NimBLECharacteristicCallbacks
    {
        /** totp payload
         *      uint8   issuer length (0 = none), then issuer bytes (UTF-8)
         *      uint8   account length, then account bytes (UTF-8)
         *      uint8   secret length, then raw secret bytes (base32-decoded)
         *      uint8   algorithm (0 = SHA1, 1 = SHA256, 2 = SHA512)
         *      uint8   digits
         *      uint16  period in seconds
         */
        void onWrite(NimBLECharacteristic* characteristic, NimBLEConnInfo& connInfo) override
        {
          Site site;
          NimBLEAttValue value = characteristic->getValue();
          const uint8_t* data = value.data();
          size_t size = value.size();
          size_t offset = 0;

          auto readU8 = [&](uint8_t& out) {
            if (offset + 1 > size) return false;
            out = data[offset++];
            return true;
          };
          auto readBytes = [&](void* out, size_t len) {
            if (offset + len > size) return false;
            memcpy(out, data + offset, len);
            offset += len;
            return true;
          };

          uint8_t iss_len;
          if (!readU8(iss_len) || iss_len >= sizeof(site.issuer) || !readBytes(site.issuer, iss_len)) {
            DEBUG_PRINTLN("invalid totp issuer");
            return;
          }

          uint8_t acc_len;
          if (!readU8(acc_len) || acc_len == 0 || acc_len >= sizeof(site.account) || !readBytes(site.account, acc_len)) {
            DEBUG_PRINTLN("invalid totp account");
            return;
          }

          uint8_t secret_len;
          if (!readU8(secret_len) || secret_len == 0 || secret_len > sizeof(site.key) || !readBytes(site.key, secret_len)) {
            DEBUG_PRINTLN("invalid totp secret");
            return;
          }
          site.keyLen = secret_len;

          if (!readU8(site.algorithm) || !readU8(site.digits) || !readBytes(&site.period, sizeof(site.period))) {
            DEBUG_PRINTLN("totp payload too short");
            memset(site.key, 0, sizeof(site.key));
            return;
          }

          if (site.algorithm > 2) {
            #if DEBUG
            Serial.printf("invalid algorithm %u\n", site.algorithm);
            #endif
          } else if (site.digits < 1 || site.digits > 9) {
            #if DEBUG
            Serial.printf("invalid digits %u\n", site.digits);
            #endif
          } else if (site.period == 0) {
            DEBUG_PRINTLN("invalid period 0");
          } else {
            if (offset != size) {
              #if DEBUG
              Serial.printf("warning: totp payload too long (%u > %u)\n", (unsigned)size, (unsigned)offset);
              #endif
            }
            if (!Sites::submitUpsert(site)) {
              DEBUG_PRINTLN("totp queue full, site dropped");
            }
          }

          memset(site.key, 0, sizeof(site.key));
        }
    } totpCallbacks;

    // A pairing waiting for the user to compare codes and confirm on the watch.
    // Written on the NimBLE task, read on the main loop.
    // pendingHandle is stored last, so once it's set pendingPin is valid.
    std::atomic<uint32_t> pendingPin{0};
    std::atomic<uint16_t> pendingHandle{BLE_HS_CONN_HANDLE_NONE};

    class ServerCallbacks : public NimBLEServerCallbacks
    {
        void onConnect(NimBLEServer* server, NimBLEConnInfo& connInfo) override
        {
            // Ask the central to pair right away (or re-encrypt if it's already
            // bonded) instead of waiting for its first protected write.
            NimBLEDevice::startSecurity(connInfo.getConnHandle());
        }

        void onDisconnect(NimBLEServer* server, NimBLEConnInfo& connInfo, int reason) override
        {
            pendingHandle = BLE_HS_CONN_HANDLE_NONE;
        }

        // Numeric comparison: both devices show the same 6-digit pin.
        // The answer comes later from BLE::answerPairing().
        void onConfirmPassKey(NimBLEConnInfo& connInfo, uint32_t pin) override
        {
            pendingPin = pin;
            pendingHandle = connInfo.getConnHandle();
        }

        void onAuthenticationComplete(NimBLEConnInfo& connInfo) override
        {
            pendingHandle = BLE_HS_CONN_HANDLE_NONE;
            // the characteristics already reject unauthenticated writes, but
            // there's no reason to keep a link that failed pairing
            if (!connInfo.isEncrypted() || !connInfo.isAuthenticated())
            {
                DEBUG_PRINTLN("pairing failed, disconnecting");
                NimBLEDevice::getServer()->disconnect(connInfo);
            }
        }
    } serverCallbacks;
}

namespace BLE
{
    void start()
    {
        if (NimBLEDevice::isInitialized()) {
          return;
        }

        NimBLEDevice::init(DEVICE_NAME);

        // Secure Connections with MITM protection: the watch has a screen and
        // yes/no buttons, so pairing uses numeric comparison. Bond so a paired
        // laptop reconnects without asking again.
        NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_YESNO);
        NimBLEDevice::setSecurityAuth(true /* bond */, true /* mitm */, true /* secure connections */);

        NimBLEServer* server = NimBLEDevice::createServer();
        // false: serverCallbacks is static, so the server must not delete it
        server->setCallbacks(&serverCallbacks, false);
        server->advertiseOnDisconnect(true);
        NimBLEService* service = server->createService(SERVICE_UUID);

        // writes need an encrypted link from a device paired with MITM protection
        constexpr uint32_t SECURE_WRITE = NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_ENC | NIMBLE_PROPERTY::WRITE_AUTHEN;

        // writable characteristic for setting the time (UTC and offset) and optionally providing WiFi credentials for future self sync
        NimBLECharacteristic* timeChar = service->createCharacteristic(TIME_UUID, SECURE_WRITE);
        timeChar->setCallbacks(&timeCallbacks);

        // writable characteristic for sending TOTP strings (otpauth://totp/ ...)
        NimBLECharacteristic* totpChar = service->createCharacteristic(TOTP_UUID, SECURE_WRITE);
        totpChar->setCallbacks(&totpCallbacks);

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

    void end() {
      if (!NimBLEDevice::isInitialized()) {
        return;
      }
      // clearAll: delete the server/services so the next start() rebuilds them
      NimBLEDevice::deinit(true);
      pendingHandle = BLE_HS_CONN_HANDLE_NONE;
      DEBUG_PRINTLN("ble off");
    }

    bool pendingPairing(uint32_t& pin)
    {
        if (pendingHandle == BLE_HS_CONN_HANDLE_NONE) return false;
        pin = pendingPin;
        return true;
    }

    void answerPairing(bool accept)
    {
        uint16_t handle = pendingHandle.exchange(BLE_HS_CONN_HANDLE_NONE);
        if (handle == BLE_HS_CONN_HANDLE_NONE) return;
        NimBLEConnInfo connInfo = NimBLEDevice::getServer()->getPeerInfoByHandle(handle);
        NimBLEDevice::injectConfirmPasskey(connInfo, accept);
    }

    bool forgetDevices()
    {
        if (!NimBLEDevice::isInitialized()) return false;

        // NimBLE won't delete a bond that includes an identity key (macOS sends
        // one) while advertising, so pause advertising around the delete.
        NimBLEAdvertising* advertising = NimBLEDevice::getAdvertising();
        advertising->stop();
        int bonds = NimBLEDevice::getNumBonds();
        bool ok = NimBLEDevice::deleteAllBonds();

        // deleteAllBonds() only drops links to bonded devices. Disconnect
        // everyone so any open link has to pair again.
        NimBLEServer* server = NimBLEDevice::getServer();
        for (uint16_t handle : server->getPeerDevices())
        {
            server->disconnect(handle);
        }
        advertising->start();

        #if DEBUG
        if (ok) Serial.printf("forgot %d device(s)\n", bonds);
        else Serial.println("failed to forget devices");
        #endif
        return ok;
    }

    bool isConnected()
    {
        NimBLEServer* server = NimBLEDevice::getServer();
        return server != nullptr && server->getConnectedCount() > 0;
    }
}
