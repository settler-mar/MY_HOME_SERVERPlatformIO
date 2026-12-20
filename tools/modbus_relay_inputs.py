#!/usr/bin/env python3
"""Read Modbus relay-module input statuses once per second.

Example:
  python3 tools/modbus_relay_inputs.py
  python3 tools/modbus_relay_inputs.py --port /dev/ttyUSB1 --addr 5
"""
import argparse
import time

import serial


def crc16(data: bytes) -> int:
    crc = 0xFFFF
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ 0xA001 if crc & 1 else crc >> 1
    return crc


def frame(payload: bytes) -> bytes:
    crc = crc16(payload)
    return payload + bytes((crc & 0xFF, crc >> 8))


def read_inputs(port: serial.Serial, address: int, count: int):
    """Return input bits, or None when the response is invalid/missing."""
    request = frame(bytes((address, 0x02, 0x00, 0x00, 0x00, count)))
    port.reset_input_buffer()
    port.write(request)
    port.flush()
    # Give an USB-RS485 adapter time to switch from transmit to receive.
    time.sleep(0.02)

    expected = 5 + ((count + 7) // 8)
    response = port.read(expected)
    # Some relay-module revisions observed on this bus omit a zero high CRC
    # byte, returning e.g. 05 02 01 A1 61 instead of 05 02 01 A1 61 00.
    if len(response) not in (expected, expected - 1):
        return None
    if response[0] != address or response[1] != 0x02:
        return None
    if response[2] != (count + 7) // 8:
        return None
    payload = response[:-2] if len(response) == expected else response[:-1]
    received_crc = response[-2] | (response[-1] << 8) if len(response) == expected else response[-1]
    calculated_crc = crc16(payload)
    if calculated_crc != received_crc and (len(response) != expected or (calculated_crc & 0xFF) != received_crc):
        return None

    data = response[3:-2] if len(response) == expected else response[3:-1]
    return [(data[index // 8] >> (index % 8)) & 1 for index in range(count)]


def main() -> int:
    parser = argparse.ArgumentParser(description="Read Modbus relay-module inputs every second")
    parser.add_argument("--port", default="/dev/ttyUSB1")
    parser.add_argument("--addr", type=int, default=5, help="Modbus address (default: 5)")
    parser.add_argument("--baud", type=int, default=9600)
    parser.add_argument("--channels", type=int, default=2, choices=(1, 2, 4, 8))
    parser.add_argument("--interval", type=float, default=1.0)
    args = parser.parse_args()

    if not 1 <= args.addr <= 247:
        parser.error("--addr must be between 1 and 247")
    if args.interval <= 0:
        parser.error("--interval must be greater than zero")

    print(f"Reading {args.channels} input(s) from Modbus addr={args.addr} "
          f"on {args.port} at {args.baud} baud. Press Ctrl+C to stop.")
    try:
        with serial.Serial(args.port, args.baud, 8, "N", 1,
                           timeout=0.5, exclusive=True) as port:
            while True:
                states = read_inputs(port, args.addr, args.channels)
                if states is None:
                    print("NO RESPONSE / INVALID CRC (check that the web monitor is closed "
                          "and that this is the adapter connected to the relay)", flush=True)
                else:
                    status = " ".join(
                        f"IN{index + 1}={'ON' if state else 'OFF'}"
                        for index, state in enumerate(states)
                    )
                    print(status, flush=True)
                time.sleep(args.interval)
    except KeyboardInterrupt:
        print("\nStopped.")
    except (OSError, serial.SerialException) as error:
        print(f"Port error: {error}")
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
