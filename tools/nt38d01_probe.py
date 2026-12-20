#!/usr/bin/env python3
"""Diagnostic probe for Eletechsup NT38D01 over Modbus RTU."""

import argparse
import os
import sys
import time

# The repository contains a legacy file named pyserial.py; keep it from
# shadowing the installed pyserial package when PyCharm runs from the root.
project_root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path = [item for item in sys.path if os.path.abspath(item or os.curdir) != project_root]

import serial
from serial.tools import list_ports


def crc16(data: bytes) -> int:
    crc = 0xFFFF
    for value in data:
        crc ^= value
        for _ in range(8):
            crc = (crc >> 1) ^ 0xA001 if crc & 1 else crc >> 1
    return crc


def frame(payload: bytes) -> bytes:
    crc = crc16(payload)
    return payload + bytes((crc & 0xFF, crc >> 8))


def read_temperature(port: serial.Serial, address: int) -> tuple[bytes, float | None]:
    request = frame(bytes((address, 0x03, 0x00, 0x00, 0x00, 0x01)))
    port.reset_input_buffer()
    port.write(request)
    port.flush()
    response = port.read(7)
    if len(response) != 7:
        return response, None
    if response[0] != address or response[1] != 0x03 or response[2] != 0x02:
        return response, None
    if crc16(response[:-2]) != response[-2] | (response[-1] << 8):
        return response, None
    raw = int.from_bytes(response[3:5], byteorder="big", signed=True)
    if raw == -2731:
        return response, None
    return response, raw / 10.0


def ports_from_args(value: str | None) -> list[str]:
    if value:
        return [value]
    return [item.device for item in list_ports.comports()]


def main() -> int:
    parser = argparse.ArgumentParser(description="Probe NT38D01 Modbus RTU temperature modules")
    parser.add_argument("--port", help="serial port, e.g. COM5 or /dev/ttyUSB0")
    parser.add_argument("--baud", type=int, default=9600)
    parser.add_argument("--start", type=int, default=1)
    parser.add_argument("--end", type=int, default=247)
    parser.add_argument("--timeout", type=float, default=0.20)
    args = parser.parse_args()

    ports = ports_from_args(args.port)
    if not ports:
        print("No serial ports found")
        return 2

    for port_name in ports:
        print(f"\nPort {port_name}, {args.baud} 8N1")
        try:
            with serial.Serial(port_name, args.baud, bytesize=8, parity="N", stopbits=1,
                               timeout=args.timeout, write_timeout=args.timeout) as port:
                for address in range(max(1, args.start), min(247, args.end) + 1):
                    response, temperature = read_temperature(port, address)
                    if temperature is not None:
                        print(f"FOUND address={address}: {temperature:.1f} C, response={response.hex(' ')}")
                    elif response:
                        print(f"address={address}: raw response={response.hex(' ')}")
                    time.sleep(0.03)
        except (OSError, serial.SerialException) as error:
            print(f"Cannot open {port_name}: {error}")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
