#!/usr/bin/env python3
"""Run the actual resource handler on a host, with isolated HTTP/FS doubles."""
from pathlib import Path
import subprocess
import tempfile


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="my-home-resource-firmware-") as directory:
        root = Path(directory)
        # BearSSL adapter for the host only. Firmware uses the platform SDK.
        include = root / "bearssl"
        include.mkdir()
        (include / "bearssl_hash.h").write_text("""#pragma once
#include <openssl/sha.h>
using br_sha256_context = SHA256_CTX;
#define br_sha256_init SHA256_Init
#define br_sha256_update SHA256_Update
inline void br_sha256_out(br_sha256_context* ctx, void* out) {
    SHA256_Final(static_cast<unsigned char*>(out), ctx);
}
""")
        binary = root / "resource-test"
        subprocess.run(["g++", "-std=c++17", "-Wno-deprecated-declarations", "-I", str(root),
                        str(Path(__file__).with_suffix(".cpp")), "-lcrypto", "-o", str(binary)], check=True)
        subprocess.run([str(binary)], check=True)
