import asyncio
import getpass
from bleak import BleakScanner, BleakClient
import struct
import sys
import time

WATCH_NAME = "ESPWatch"
CHR_UUID = "0a0bc9b6-3333-4f1c-b18a-58b11d03fe0a"

def time_payload():
  # int64 UTC Unix seconds + int16 UTC offset in minutes, little-endian
  now = time.time()
  offset_minutes = time.localtime(now).tm_gmtoff // 60
  # <: little endian    q: long long    h: short
  return struct.pack("<qh", int(round(now)), offset_minutes), offset_minutes

def wifi_payload(ssid, pw):
  # uint8 ssid length + ssid bytes, uint8 pw length + pw bytes
  ssid_b = ssid.encode("utf-8")
  pw_b = pw.encode("utf-8")
  return bytes([len(ssid_b)]) + ssid_b + bytes([len(pw_b)]) + pw_b

def ask_wifi():
  # returns (ssid, pw), or None to send only the time
  ssid = input("Wi-Fi SSID (blank to skip): ")
  if not ssid:
    return None
  if len(ssid.encode("utf-8")) > 32:
    raise ValueError("SSID must be at most 32 bytes")
  pw = getpass.getpass("Wi-Fi password: ")
  if len(pw.encode("utf-8")) > 64:
    raise ValueError("password must be at most 64 bytes")
  return ssid, pw

async def sync_time():
  # prompt before connecting so the connection isn't held open while typing
  try:
    wifi = ask_wifi()
  except ValueError as e:
    print(e, file=sys.stderr)
    return 1

  dev = await BleakScanner.find_device_by_name(WATCH_NAME, timeout = 5)
  if dev is None:
    print("Device not found", file=sys.stderr)
    return 1
  print("Device found!", file=sys.stderr)

  async with BleakClient(dev) as client:
    payload, offset_minutes = time_payload()
    if wifi is not None:
      payload += wifi_payload(*wifi)
    await client.write_gatt_char(CHR_UUID, payload, response=True)

  sign = "+" if offset_minutes >= 0 else "-"
  print(f"Set time to {time.strftime('%Y-%m-%d %H:%M:%S')} "
        f"(UTC{sign}{abs(offset_minutes) // 60:02}:{abs(offset_minutes) % 60:02})", file=sys.stderr)
  if wifi is not None:
    print(f"Sent Wi-Fi credentials for {wifi[0]}", file=sys.stderr)
  return 0

if __name__ == "__main__":
  sys.exit(asyncio.run(sync_time()))
