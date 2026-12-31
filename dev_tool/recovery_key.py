Import("env")

import subprocess
from pathlib import Path
from SCons.Script import COMMAND_LINE_TARGETS

# Resource-only targets need an include for preprocessing, not a signing key.
# Refuse to compile firmware with this placeholder if a target graph changes.
targets = set(COMMAND_LINE_TARGETS)
resource_only = bool(targets) and targets <= {"resources", "buildfs", "uploadfs", "uploadfsota"}
if resource_only:
    directory = Path(env.subst("$BUILD_DIR")) / "recovery-resource-scan"
    directory.mkdir(parents=True, exist_ok=True)
    (directory / "recovery_key.h").write_text(
        '#ifndef MY_HOME_RESOURCE_SCAN\n#error "Recovery key required for firmware"\n#endif\n'
        'static const unsigned char recoveryPublicKey[] = {0};\n', encoding="ascii")
    env.Append(CPPPATH=[str(directory)])
else:
    # В каталог сборки попадает только открытый ключ.
    directory = Path(env.subst("$BUILD_DIR")) / "recovery"
    directory.mkdir(parents=True, exist_ok=True)
    subprocess.run([
        env.subst("$PYTHONEXE"), env.subst("$PROJECT_DIR/tools/recovery_ota.py"),
        "prepare", env.subst("$PIOENV"), "--header", str(directory / "recovery_key.h"),
    ], check=True)
    env.Append(CPPPATH=[str(directory)])
