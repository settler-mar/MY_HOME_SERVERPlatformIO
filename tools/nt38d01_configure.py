#!/usr/bin/env python3
"""Stand configurator for Eletechsup NT38D01 (1 channel) and NT18B07 (7 channels):
finds the device at any baud/address, sets a unique Modbus address, forces
baud=9600, verifies and reads temperatures from all channels.

Usage:
  python3 tools/nt38d01_configure.py                           # list bus @ 9600
  python3 tools/nt38d01_configure.py --port /dev/ttyUSB0 --addr 5
  python3 tools/nt38d01_configure.py --from 1 --addr 7         # skip scan: 1 -> 7
  python3 tools/nt38d01_configure.py --from 7 --addr 7         # just verify addr 7
"""
import argparse
import glob
import os
import sys
import time

# repo-local pyserial.py shim may be present; keep stdlib pyserial.
project_root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path = [p for p in sys.path if os.path.abspath(p or os.curdir) != project_root]

import serial

PORT_GLOB = "/dev/ttyUSB*"
PRIMARY_BAUD = 9600
FALLBACK_BAUDS = (4800, 19200, 38400, 2400, 1200)
BAUD_CODES = {1200: 0, 2400: 1, 4800: 2, 9600: 3, 19200: 4}
# NT18B07 protocol map: 0x00FD = automatic report interval,
# 0x00FE = Modbus address, 0x00FF = baud code.
NT18B07_AUTO_REPORT_REG = 0x00FD
NT18B07_ADDR_REG = 0x00FE
NT18B07_BAUD_REG = 0x00FF
# NT38D01 uses the older map: 0x00FD = Modbus address,
# 0x00FE = baud code. It has no NT18B07 automatic-report register.
NT38D01_ADDR_REG = 0x00FD
NT38D01_BAUD_REG = 0x00FE


def crc16(data: bytes) -> int:
    crc = 0xFFFF
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = (crc >> 1) ^ 0xA001 if crc & 1 else crc >> 1
    return crc


def frame(payload: bytes) -> bytes:
    c = crc16(payload)
    return payload + bytes((c & 0xFF, c >> 8))


def check_crc(data: bytes) -> bool:
    if len(data) < 4:
        return False
    received = data[-2] | (data[-1] << 8)
    return crc16(data[:-2]) == received


def read_channels(port: serial.Serial, address: int, count: int):
    """Read `count` holding registers starting at 0x0000. Returns list of
    temperatures (floats, or None for a disconnected probe), or None if the
    device didn't answer at all / replied with an exception / bad CRC."""
    req = frame(bytes((address, 0x03, 0x00, 0x00, 0x00, count)))
    port.reset_input_buffer()
    port.write(req)
    port.flush()
    expected = 5 + 2 * count
    rsp = port.read(expected)
    if len(rsp) != expected or rsp[0] != address or rsp[1] != 0x03 or rsp[2] != 2 * count:
        return None
    if not check_crc(rsp):
        return None
    out = []
    for i in range(count):
        raw = int.from_bytes(rsp[3 + 2 * i: 5 + 2 * i], "big", signed=True)
        out.append(None if raw == -2731 else raw / 10.0)
    return out


def detect(port: serial.Serial, address: int):
    """Return ('NT18B07', [t1..t7]) or ('NT38D01', [t1]) or None."""
    v = read_channels(port, address, 7)
    if v is not None:
        return "NT18B07", v
    v = read_channels(port, address, 1)
    if v is not None:
        return "NT38D01", v
    return None


def write_register(port: serial.Serial, address: int, reg: int, value: int) -> bytes:
    req = frame(bytes((address, 0x06, reg >> 8, reg & 0xFF, value >> 8, value & 0xFF)))
    port.reset_input_buffer()
    port.write(req)
    port.flush()
    return port.read(8)


def valid_write_echo(response: bytes, address: int, reg: int, value: int) -> bool:
    expected = frame(bytes((address, 0x06, reg >> 8, reg & 0xFF,
                            value >> 8, value & 0xFF)))
    return response == expected and check_crc(response)


def scan_one_baud(port_name: str, baud: int, address_range=range(1, 255),
                  progress: bool = False):
    """Return list of (baud, addr, model, temps) at ONE baud rate."""
    results = []
    addresses = list(address_range)
    total = len(addresses)
    tty = progress and sys.stderr.isatty()
    try:
        with serial.Serial(port_name, baud, 8, "N", 1,
                           timeout=0.1 if baud >= 4800 else 0.3) as s:
            for i, a in enumerate(addresses, 1):
                if progress and (i == 1 or i == total or i % 10 == 0):
                    msg = f"  [{baud}] {i:3d}/{total}  found={len(results)}"
                    sys.stderr.write(("\r" + msg) if tty else (msg + "\n"))
                    sys.stderr.flush()
                d = detect(s, a)
                if d is not None:
                    model, temps = d
                    results.append((baud, a, model, temps))
            if progress and tty:
                sys.stderr.write("\r" + " " * 60 + "\r")
                sys.stderr.flush()
    except (OSError, serial.SerialException) as e:
        print(f"  port error at {baud}: {e}")
    return results


def scan(port_name: str, address_range=range(1, 255), progress: bool = False):
    """Scan at 9600 first; only if nothing is found there, try other bauds."""
    found = scan_one_baud(port_name, PRIMARY_BAUD, address_range, progress=progress)
    if found:
        return found
    for baud in FALLBACK_BAUDS:
        found = scan_one_baud(port_name, baud, address_range, progress=progress)
        if found:
            return found
    return []


def probe_address(port_name: str, address: int):
    """Try to find a device at a specific `address` across 9600 then fallback
    bauds. Returns (baud, model, temps) or None. Much faster than scan() when
    the caller already knows which address the sensor is on."""
    for baud in (PRIMARY_BAUD,) + FALLBACK_BAUDS:
        try:
            with serial.Serial(port_name, baud, 8, "N", 1,
                               timeout=0.1 if baud >= 4800 else 0.3) as s:
                d = detect(s, address)
                if d is not None:
                    model, temps = d
                    return baud, model, temps
        except (OSError, serial.SerialException) as e:
            print(f"  port error at {baud}: {e}")
            return None
    return None


def fmt_temps(temps):
    return ", ".join(f"{t:.1f}" if t is not None else "—" for t in temps)


def pick_port() -> str:
    ports = sorted(glob.glob(PORT_GLOB))
    if not ports:
        print(f"No ports matching {PORT_GLOB}.")
        sys.exit(2)
    if len(ports) == 1:
        return ports[0]
    print(f"Ports matching {PORT_GLOB}:")
    for i, p in enumerate(ports):
        print(f"  [{i}] {p}")
    choice = input(f"Select port [0..{len(ports)-1}] (default 0): ").strip()
    return ports[int(choice) if choice else 0]


def try_set_address(port: serial.Serial, old_addr: int, new_addr: int,
                    reg: int, channels: int, retries: int = 6):
    """Write new_addr into holding register `reg` at `old_addr`, then probe
    `new_addr` with 1-channel reads. Returns a `temps` list on success, else None."""
    echo = write_register(port, old_addr, reg, new_addr)
    echo_hex = echo.hex(' ') or '(empty)'
    print(f"  write reg=0x{reg:04X} value={new_addr}  echo: {echo_hex}")
    if not valid_write_echo(echo, old_addr, reg, new_addr):
        print("  invalid write response (expected an exact Modbus FC06 echo)")
        return None
    for attempt in range(retries):
        time.sleep(0.5)
        v = read_channels(port, new_addr, 1)
        if v is not None:
            full = read_channels(port, new_addr, channels)
            return full if full is not None else v
    return None


def disable_auto_report(port: serial.Serial, address: int) -> bool:
    response = write_register(port, address, NT18B07_AUTO_REPORT_REG, 0)
    echo_hex = response.hex(' ') or '(empty)'
    print(f"  disable automatic reporting: echo: {echo_hex}")
    return valid_write_echo(response, address, NT18B07_AUTO_REPORT_REG, 0)


def configure(port_name: str, new_address: int, from_address: int = None,
              reg_override: int = None) -> int:
    print(f"\n== NT38D01/NT18B07 configurator on {port_name} ==")
    print(f"Target: address={new_address}, baud=9600"
          + (f"  (source addr: {from_address})" if from_address is not None else "") + "\n")

    # [0] fast-path: already at target address on 9600?
    print(f"[0/5] Probing 9600 at target addr={new_address}...")
    try:
        with serial.Serial(port_name, 9600, 8, "N", 1, timeout=0.2) as s:
            d = detect(s, new_address)
    except (OSError, serial.SerialException) as e:
        print(f"  port error: {e}")
        return 1
    if d is not None:
        model, temps = d
        if model == "NT18B07":
            with serial.Serial(port_name, 9600, 8, "N", 1, timeout=0.3) as s:
                if not disable_auto_report(s, new_address):
                    print("  FAILED: device did not acknowledge disabling automatic reporting")
                    return 1
            print("  automatic reporting disabled")
        print(f"  Already configured: {model} addr={new_address}, baud=9600, [{fmt_temps(temps)}] °C")
        print(f"\n[live] 5 samples, 1s each:")
        with serial.Serial(port_name, 9600, 8, "N", 1, timeout=0.3) as s:
            for i in range(5):
                v = read_channels(s, new_address, len(temps))
                print(f"  #{i+1}: [{fmt_temps(v)}] °C" if v is not None else f"  #{i+1}: NO RESPONSE")
                time.sleep(1.0)
        print(f"\n✓ No changes needed ({model}, addr={new_address}, baud=9600)")
        return 0

    # [1] Fast path: if the caller told us the source address, don't scan 1..254.
    if from_address is not None:
        print(f"  not at target.\n[1/5] Probing source addr={from_address} across bauds...")
        probed = probe_address(port_name, from_address)
        if probed is None:
            print(f"  NO RESPONSE at addr={from_address} on any baud (9600 then {','.join(str(b) for b in FALLBACK_BAUDS)}).")
            print("  Verify the sensor is powered and wired; or omit --from to run full scan.")
            return 1
        baud, model, temps = probed
        addr = from_address
        print(f"  Found: model={model}, baud={baud}, addr={addr}, channels=[{fmt_temps(temps)}] °C")
    else:
        print("  not at target, running full scan.\n")
        print("[1/5] Scanning bus (9600 first; fallback to 4800/19200/38400/2400/1200)...")
        found = scan(port_name, progress=True)
        if not found:
            print("  NO DEVICE FOUND. Check power, A/B wiring, and that only ONE sensor is on the bus.")
            return 1
        if len(found) > 1:
            print(f"  WARNING: multiple devices found: {found}")
            print("  Keep only one sensor on the bus, or pass --from <addr>, and retry.")
            return 1
        baud, addr, model, temps = found[0]
        print(f"  Found: model={model}, baud={baud}, addr={addr}, channels=[{fmt_temps(temps)}] °C")
    channels = len(temps)

    # 1. Set address if needed
    if addr != new_address:
        if new_address < 1 or new_address > 247:
            print(f"  invalid new address {new_address} (1..247)")
            return 1

        if reg_override is not None:
            address_reg = reg_override
        elif model == "NT18B07":
            address_reg = NT18B07_ADDR_REG
        else:
            address_reg = NT38D01_ADDR_REG

        print(f"\n[2/5] Writing address {addr} -> {new_address} at baud {baud} "
              f"(register: 0x{address_reg:04X})...")

        verified = None
        used_reg = None
        with serial.Serial(port_name, baud, 8, "N", 1, timeout=0.3) as s:
            if model == "NT18B07":
                if not disable_auto_report(s, addr):
                    print("  FAILED: device did not acknowledge disabling automatic reporting")
                    return 1
                print("  automatic reporting disabled")

            verified = try_set_address(s, addr, new_address, address_reg, channels, retries=6)
            if verified is not None:
                used_reg = address_reg

            if verified is None:
                print(f"\n  Device did not respond at addr={new_address} after writing the address.")
                print(f"  Power-cycle may be required for this device revision.")
                input(f"  Power-cycle the sensor now, then press Enter to verify at {baud}...")
                for attempt in range(10):
                    time.sleep(0.5)
                    v = read_channels(s, new_address, 1)
                    if v is not None:
                        full = read_channels(s, new_address, channels)
                        verified = full if full is not None else v
                        used_reg = address_reg
                        break

            if verified is None:
                print(f"\n  verify at new address FAILED — device did not respond on {baud}.")
                print(f"  Check the protocol revision and use --reg 0xNNNN only if its manual specifies a different map.")
                return 1
            print(f"\n  verified at addr={new_address} via reg=0x{used_reg:04X}: "
                  f"[{fmt_temps(verified)}] °C")
        addr = new_address
    else:
        print("\n[2/5] Address already matches, skip.")

    # 2. Set baud to 9600 if needed
    if baud != 9600:
        print(f"\n[3/5] Writing baud {baud} -> 9600 at baud {baud}...")
        with serial.Serial(port_name, baud, 8, "N", 1, timeout=0.3) as s:
            baud_reg = NT18B07_BAUD_REG if model == "NT18B07" else NT38D01_BAUD_REG
            echo = write_register(s, addr, baud_reg, BAUD_CODES[9600])
            print(f"  echo: {echo.hex(' ') or '(empty)'}")
            if not valid_write_echo(echo, addr, baud_reg, BAUD_CODES[9600]):
                print("  FAILED: invalid baud-register response")
                return 1
        print("\n  Sensor applies baud only AFTER power-cycle.")
        input("  Power-cycle this sensor now, then press Enter to verify at 9600...")
    else:
        print("\n[3/5] Baud already 9600, skip.")

    # 3. Verify final state at 9600
    print(f"\n[4/5] Verifying at 9600, addr={addr}...")
    with serial.Serial(port_name, 9600, 8, "N", 1, timeout=0.3) as s:
        v = read_channels(s, addr, channels)
        if v is None:
            print(f"  FAILED: no response at 9600/addr={addr}")
            if baud != 9600:
                print("  (did you power-cycle the sensor?)")
            return 1
        print(f"  OK: {model} addr={addr}, baud=9600, [{fmt_temps(v)}] °C")

    # 4. Multi-sample temperature read
    print(f"\n[5/5] Live readings (5 samples, 1s each):")
    with serial.Serial(port_name, 9600, 8, "N", 1, timeout=0.3) as s:
        for i in range(5):
            v = read_channels(s, addr, channels)
            print(f"  #{i+1}: [{fmt_temps(v)}] °C" if v is not None else f"  #{i+1}: NO RESPONSE")
            time.sleep(1.0)

    print(f"\n✓ {model} configured: addr={addr}, baud=9600, channels={channels}")
    return 0


def list_bus(port_name: str) -> int:
    print(f"\n== Bus scan on {port_name} @ 9600 ==\n")
    found = scan_one_baud(port_name, PRIMARY_BAUD, progress=True)
    if not found:
        print("No devices found at 9600.")
        return 1
    max_ch = max(len(temps) for _, _, _, temps in found)
    headers = ["addr", "model"] + [f"ch{i+1}" for i in range(max_ch)]
    rows = []
    for _, addr, model, temps in sorted(found, key=lambda r: r[1]):
        cells = [str(addr), model]
        for i in range(max_ch):
            if i < len(temps):
                cells.append(f"{temps[i]:.1f}" if temps[i] is not None else "—")
            else:
                cells.append("")
        rows.append(cells)
    widths = [max(len(h), *(len(r[i]) for r in rows)) for i, h in enumerate(headers)]
    def row(cells): return "  ".join(c.ljust(widths[i]) for i, c in enumerate(cells))
    print(row(headers))
    print(row(["-" * w for w in widths]))
    for r in rows:
        print(row(r))
    print(f"\n{len(found)} device(s) on the bus.")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description="Configure or list NT38D01/NT18B07 sensors")
    ap.add_argument("--port", help="serial port (default: /dev/ttyUSB*)")
    ap.add_argument("--addr", type=int,
                    help="new Modbus address (1..247); omit to just list the bus at 9600")
    ap.add_argument("--from", dest="from_address", type=int,
                    help="current (source) address of the sensor; skips the 1..254 scan")
    ap.add_argument("--reg", dest="reg_override", type=lambda s: int(s, 0),
                    help="override address holding register; default: 0x00FE for NT18B07, 0x00FD for NT38D01")
    args = ap.parse_args()

    port_name = args.port or pick_port()
    if args.addr is None:
        return list_bus(port_name)
    if not 1 <= args.addr <= 247:
        print(f"invalid --addr {args.addr} (1..247)")
        return 2
    if args.from_address is not None and not 1 <= args.from_address <= 247:
        print(f"invalid --from {args.from_address} (1..247)")
        return 2
    return configure(port_name, args.addr, args.from_address, args.reg_override)


if __name__ == "__main__":
    raise SystemExit(main())
