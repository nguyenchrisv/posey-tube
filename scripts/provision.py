#!/usr/bin/env python3
"""Provision posey-tube over USB serial without logging secret values.

Linux/macOS, Python standard library only. The firmware accepts values as hex
so spaces and punctuation are not interpreted by the line protocol. No value is
written to a file, printed, or included in an exception.
"""

from __future__ import annotations

import argparse
import getpass
import glob
import os
import select
import stat
import sys
import termios
import time
from dataclasses import dataclass


@dataclass(frozen=True)
class Secrets:
    ssid: str
    wifi_password: str
    api_token: str
    ota_password: str


def validate(secrets: Secrets) -> None:
    if not 1 <= len(secrets.ssid.encode()) <= 32 or "\x00" in secrets.ssid:
        raise ValueError("SSID must be 1..32 bytes with no NUL")
    if not 8 <= len(secrets.wifi_password) <= 63:
        raise ValueError("Wi-Fi password must be 8..63 characters")
    if any(not 32 <= ord(c) <= 126 for c in secrets.wifi_password):
        raise ValueError("Wi-Fi password must be printable ASCII")
    if not 32 <= len(secrets.api_token) <= 128:
        raise ValueError("API token must be 32..128 characters")
    if not 16 <= len(secrets.ota_password) <= 64:
        raise ValueError("OTA password must be 16..64 characters")
    for value in (secrets.api_token, secrets.ota_password):
        if any(not 33 <= ord(c) <= 126 for c in value):
            raise ValueError("tokens/passwords must be printable ASCII without spaces")


def set_command(key: str, value: str) -> str:
    return f"SET {key} {value.encode().hex()}"


def exchange(port, command: str, accepted: tuple[str, ...], timeout: float = 5.0) -> str:
    port.write_line(command)
    deadline = time.monotonic() + timeout
    ignored_prefixes = (
        "posey-tube XIAO ESP32-C6 ready",
        "HTTP 8090 ",
        "mDNS: ",
        "PROVISIONING REQUIRED: ",
        "WARNING: stored state ",
        "WARNING: invalid stored state ",
        "ERROR: persistent state ",
        "ERROR: provisioning storage ",
    )
    while True:
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            raise TimeoutError("device response timed out")
        response = port.read_line(timeout=remaining)
        if response in accepted:
            return response
        if response.startswith("ERR "):
            raise RuntimeError(response)
        if not response or response.startswith(ignored_prefixes):
            continue
        # Never include the command or arbitrary received text: either could
        # contain a secret if a peer echoes input.
        raise RuntimeError("unexpected device response")


def provision(port, secrets: Secrets) -> None:
    validate(secrets)
    exchange(port, "POSEY_PROVISION_V1", ("READY",))
    for key, value in (
        ("WIFI_SSID", secrets.ssid),
        ("WIFI_PASSWORD", secrets.wifi_password),
        ("API_TOKEN", secrets.api_token),
        ("OTA_PASSWORD", secrets.ota_password),
    ):
        exchange(port, set_command(key, value), ("OK",))
    exchange(port, "COMMIT", ("COMMITTED",))


def query_status(port) -> str:
    return exchange(port, "STATUS", ("STATUS PROVISIONED", "STATUS UNPROVISIONED"))


class PosixSerial:
    """Small 115200 8N1 serial adapter; avoids a pyserial dependency."""

    def __init__(self, path: str):
        self.fd = os.open(path, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        try:
            attrs = termios.tcgetattr(self.fd)
            attrs[0] = 0  # iflag
            attrs[1] = 0  # oflag
            attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
            attrs[3] = 0  # lflag
            attrs[4] = termios.B115200
            attrs[5] = termios.B115200
            attrs[6][termios.VMIN] = 0
            attrs[6][termios.VTIME] = 0
            termios.tcsetattr(self.fd, termios.TCSANOW, attrs)
            termios.tcflush(self.fd, termios.TCIOFLUSH)
        except Exception:
            os.close(self.fd)
            raise
        self.buffer = bytearray()

    def close(self) -> None:
        if self.fd >= 0:
            os.close(self.fd)
            self.fd = -1

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()

    def write_line(self, line: str) -> None:
        data = line.encode("ascii") + b"\n"
        deadline = time.monotonic() + 5
        while data:
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise TimeoutError("serial write timed out")
            _, writable, _ = select.select([], [self.fd], [], remaining)
            if not writable:
                continue
            written = os.write(self.fd, data)
            data = data[written:]

    def read_line(self, timeout: float) -> str:
        deadline = time.monotonic() + timeout
        while True:
            newline = self.buffer.find(b"\n")
            if newline >= 0:
                raw = bytes(self.buffer[:newline])
                del self.buffer[: newline + 1]
                return raw.rstrip(b"\r").decode("ascii", errors="replace").strip()
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise TimeoutError("device response timed out")
            readable, _, _ = select.select([self.fd], [], [], remaining)
            if not readable:
                continue
            chunk = os.read(self.fd, 256)
            if chunk:
                self.buffer.extend(chunk)


def detect_ports() -> list[str]:
    patterns = ("/dev/ttyACM*", "/dev/ttyUSB*", "/dev/cu.usbmodem*", "/dev/cu.usbserial*")
    result = []
    for pattern in patterns:
        for path in sorted(glob.glob(pattern)):
            try:
                if stat.S_ISCHR(os.stat(path).st_mode):
                    result.append(path)
            except OSError:
                pass
    return result


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", help="USB serial device (for example /dev/ttyACM0)")
    parser.add_argument("--ssid", default="CCTW-IoT", help="Wi-Fi SSID (not hidden)")
    parser.add_argument("--status", action="store_true", help="only query provisioning status")
    args = parser.parse_args(argv)
    path = args.port
    if not path:
        ports = detect_ports()
        if len(ports) != 1:
            parser.error("specify --port; detected: " + (", ".join(ports) or "none"))
        path = ports[0]

    try:
        secrets = None
        if not args.status:
            wifi = getpass.getpass("Wi-Fi password (hidden): ")
            token = getpass.getpass("POSEY_TUBE_TOKEN (hidden): ")
            token_confirm = getpass.getpass("Confirm API token (hidden): ")
            ota = getpass.getpass("New OTA password, 16+ chars (hidden): ")
            ota_confirm = getpass.getpass("Confirm OTA password (hidden): ")
            if token != token_confirm or ota != ota_confirm:
                print("ERROR: confirmation does not match; nothing was written", file=sys.stderr)
                return 2
            secrets = Secrets(args.ssid, wifi, token, ota)
            validate(secrets)

        with PosixSerial(path) as port:
            if args.status:
                print(query_status(port))
            else:
                provision(port, secrets)
                print("Provisioning committed; device is restarting. No secrets were printed or saved.")
    except (OSError, RuntimeError, TimeoutError, ValueError) as exc:
        print(f"ERROR: provisioning failed: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except KeyboardInterrupt:
        print("\nCancelled; no further values were sent.", file=sys.stderr)
        raise SystemExit(130)
