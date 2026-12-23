#!/usr/bin/env python3
"""Подготовка ключа и передача приложения в аварийном режиме MY_HOME."""

import argparse
import hashlib
import http.client
import ipaddress
import os
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]
PROFILES = ("industrial_panel_eth01", "rs485_gateway_eth01", "kc868_a2_curtain_master_recovery")
NETWORKS = tuple(map(ipaddress.IPv4Network, ("10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16")))


def key_path(profile):
    if profile not in PROFILES:
        raise ValueError("Неизвестный профиль.")
    directory = os.environ.get("MY_HOME_RECOVERY_DIR") or "~/.config/my_home/recovery"
    path = Path(directory).expanduser() / f"{profile}.pem"
    if path.is_symlink():
        raise ValueError("Вместо ключа указана ссылка.")
    return path


def openssl(*args, data=b""):
    return subprocess.run(["openssl", *args], input=data, stdout=subprocess.PIPE, check=True).stdout


def prepare(profile, header):
    path = key_path(profile)
    if header.suffix != ".h" or header.is_symlink():
        raise ValueError("Укажите обычный файл заголовка .h.")
    path.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
    if not path.exists():
        key = openssl("ecparam", "-name", "prime256v1", "-genkey", "-noout")
        fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
        with os.fdopen(fd, "wb") as file:
            file.write(key)
    public = openssl("pkey", "-in", path, "-pubout", "-outform", "DER")
    values = ", ".join(f"0x{byte:02x}" for byte in public)
    content = f"static const unsigned char recoveryPublicKey[] = {{{values}}};\n".encode("ascii")
    if not header.exists() or header.read_bytes() != content:
        header.parent.mkdir(parents=True, exist_ok=True)
        header.write_bytes(content)


def send(profile, host):
    key = key_path(profile)
    address = ipaddress.IPv4Address(host)
    if not any(address in network for network in NETWORKS):
        raise ValueError("Нужен адрес IPv4 частной сети.")
    path = ROOT / ".pio/build" / profile / "firmware.bin"
    if path.is_symlink():
        raise ValueError("Вместо образа указана ссылка.")
    image = path.read_bytes()
    marker = f"MY_HOME_RECOVERY:{profile}".encode("ascii")
    if not image.startswith(b"\xe9") or marker not in image:
        raise ValueError("Образ приложения не соответствует профилю.")
    if not key.is_file():
        raise ValueError("Нет ключа для подписи. Восстановите исходный ключ профиля.")
    if openssl("pkey", "-in", key, "-pubout", "-outform", "DER") not in image:
        raise ValueError("В образе нет открытого ключа этого профиля. Проверьте сборку.")
    digest = hashlib.sha256(image).hexdigest()
    conn = http.client.HTTPConnection(str(address), timeout=10)
    try:
        conn.request("GET", "/recovery")
        response = conn.getresponse()
        if response.status != 200:
            raise ValueError(f"Проверка режима не прошла. HTTP {response.status}.")
        challenge = response.read(128).rstrip(b"\r\n")
        if not re.fullmatch(re.escape(marker) + rb" [0-9a-f]{32}", challenge):
            raise ValueError("Проверьте профиль и аварийный режим платы.")
    finally:
        conn.close()

    message = challenge + f" {len(image)} {digest}".encode("ascii")
    headers = {
        "Content-Type": "application/octet-stream",
        "Content-Length": str(len(image)),
        "X-SHA256": digest,
        "X-Auth": openssl("dgst", "-sha256", "-sign", key, data=message).hex(),
    }
    conn = http.client.HTTPConnection(str(address), timeout=120)
    try:
        conn.request("POST", "/recovery", body=image, headers=headers)
        response = conn.getresponse()
        if response.status != 200:
            raise ValueError(f"Загрузка не подтверждена. HTTP {response.status}.")
    finally:
        conn.close()
    print("Плата приняла образ для перезапуска. Проверьте версию после запуска.")


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    commands = parser.add_subparsers(dest="action", required=True)
    create = commands.add_parser("prepare", help="Создать ключ до сборки.")
    create.add_argument("profile", choices=PROFILES)
    create.add_argument("--header", type=Path, required=True)
    upload = commands.add_parser("send", help="Передать firmware.bin.", allow_abbrev=False)
    upload.add_argument("profile", choices=PROFILES)
    upload.add_argument("ip")
    upload.add_argument("--confirm", action="store_true", required=True, help="Разрешить запись на плату.")
    args = parser.parse_args()
    try:
        if args.action == "prepare":
            prepare(args.profile, args.header)
        else:
            send(args.profile, args.ip)
    except (OSError, ValueError, EOFError, http.client.HTTPException, subprocess.CalledProcessError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
