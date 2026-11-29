import asyncio
import base64
from bleak import BleakScanner, BleakClient
import struct
import sys
from urllib.parse import urlsplit, unquote, parse_qsl

WATCH_NAME = "ESPWatch"
CHR_UUID = "e67437ef-ceb7-4204-a4fd-db52d450b3d8"

ALGORITHMS = {"SHA1": 0, "SHA256": 1, "SHA512": 2}

def decode_secret(s):
    # otpauth secrets are usually unpadded and may be lowercase or contain spaces
    s = s.replace(" ", "").replace("-", "").upper().rstrip("=")
    s += "=" * (-len(s) % 8)
    try:
        return base64.b32decode(s)
    except ValueError as e:
        raise ValueError(f"invalid base32 secret: {e}") from None

def parse_totp_uri(uri):
    parts = urlsplit(uri)
    if parts.scheme.lower() != "otpauth" or parts.netloc.lower() != "totp":
        raise ValueError("invalid totp prefix")

    # label is "issuer:account" or "account"; split before unquoting so an
    # encoded ':' (%3A) is still treated as the separator, as the spec allows
    label = unquote(parts.path.lstrip("/"))
    if not label:
        raise ValueError("missing account")
    issuer = ""
    if ":" in label:
        issuer, account = label.split(":", 1)
        account = account.lstrip() # spec allows spaces after the colon
        if ":" in account:
            raise ValueError("issuer and account should not contain ':'")
    else:
        account = label
    if not account:
        raise ValueError("missing account")

    secret = None
    algorithm = "SHA1"
    period = 30
    digits = 6

    # parse_qsl unquotes values and keeps '=' inside them (e.g. base32 padding)
    for k, v in parse_qsl(parts.query, keep_blank_values=True, strict_parsing=bool(parts.query)):
        k = k.lower()
        if k == "secret":
            secret = decode_secret(v)
        elif k == "issuer":
            issuer = v
        elif k == "digits":
            digits = int(v)
        elif k == "algorithm":
            algorithm = v.upper()
            if algorithm not in ALGORITHMS:
                raise ValueError("invalid algorithm")
        elif k == "period":
            period = int(v)

    if not secret:
        raise ValueError("missing secret")
    if not 1 <= digits <= 9:
        raise ValueError("digits must be 1-9")
    if not 1 <= period <= 0xFFFF:
        raise ValueError("period must be 1-65535")

    return {
        "issuer": issuer,
        "account": account,
        "secret": secret,
        "algorithm": algorithm,
        "period": period,
        "digits": digits
    }

def length_prefixed(b, name):
    if len(b) > 255:
        raise ValueError(f"{name} is longer than 255 bytes")
    return bytes([len(b)]) + b

def build_totp_payload(uri):
    """
    TOTP characteristic payload (little-endian):
      uint8   issuer length (0 = none), then issuer bytes (UTF-8)
      uint8   account length, then account bytes (UTF-8)
      uint8   secret length, then raw secret bytes (base32-decoded)
      uint8   algorithm (0 = SHA1, 1 = SHA256, 2 = SHA512)
      uint8   digits
      uint16  period in seconds
    """
    res = parse_totp_uri(uri)

    return (
        length_prefixed(res["issuer"].encode("utf-8"), "issuer")
        + length_prefixed(res["account"].encode("utf-8"), "account")
        + length_prefixed(res["secret"], "secret")
        + struct.pack("<BBH", ALGORITHMS[res["algorithm"]], res["digits"], res["period"])
    )

async def main():
    uri = input("enter totp uri (otpauth://totp/ ...): ").strip()
    try:
        payload = build_totp_payload(uri)
    except ValueError as e:
        print(e, file=sys.stderr)
        return 1

    dev = await BleakScanner.find_device_by_name(WATCH_NAME, timeout = 5)
    if dev is None:
        print("Device not found", file=sys.stderr)
        return 1
    print("Device found!", file=sys.stderr)

    async with BleakClient(dev) as client:
        await client.write_gatt_char(CHR_UUID, payload, response=True)
    print("Sent TOTP secret", file=sys.stderr)
    return 0

if __name__ == "__main__":
    sys.exit(asyncio.run(main()))
