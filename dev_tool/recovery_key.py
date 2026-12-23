Import("env")

import subprocess
from pathlib import Path

# В каталог сборки попадает только открытый ключ.
directory = Path(env.subst("$BUILD_DIR")) / "recovery"
directory.mkdir(parents=True, exist_ok=True)
subprocess.run([
    env.subst("$PYTHONEXE"), env.subst("$PROJECT_DIR/tools/recovery_ota.py"),
    "prepare", env.subst("$PIOENV"), "--header", str(directory / "recovery_key.h"),
], check=True)
env.Append(CPPPATH=[str(directory)])
