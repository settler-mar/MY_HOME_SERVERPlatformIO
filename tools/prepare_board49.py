#!/usr/bin/env python3
"""Prepare the standalone board 49 page for the exact experimental firmware."""

from pathlib import Path

TOOLS = Path(__file__).resolve().parent
ROOT = TOOLS.parent
OUTPUT = ROOT / "tmp" / "board49-test.html"


def prepare(html, cases, version):
    if version not in ("3.9.5-1", "3.9.5-2", "3.9.5-5"):
        raise ValueError("Допустимы только версии 3.9.5-1, 3.9.5-2 и 3.9.5-5")
    include = '<script src="board49-cases.js"></script>'
    guard = "d.version==='3.9.5-1'"
    if html.count(include) != 1 or html.count(guard) != 1:
        raise ValueError("Проверьте подключение сценариев и проверку версии в шаблоне")
    if not cases.strip() or "</script" in cases.lower():
        raise ValueError("Проверьте содержимое board49-cases.js")
    html = html.replace(guard, f"d.version==='{version}'")
    return html.replace(include, f"<script>\n{cases}\n</script>")


def main():
    version = (ROOT / "VERSION").read_text(encoding="utf-8").strip()
    html = prepare((TOOLS / "board49-test.html").read_text(encoding="utf-8"),
                   (TOOLS / "board49-cases.js").read_text(encoding="utf-8"), version)
    OUTPUT.parent.mkdir(exist_ok=True)
    target = OUTPUT.with_name(f"board49-{version}.html") if version == "3.9.5-5" else OUTPUT
    target.write_text(html, encoding="utf-8")
    print(f"{target} · {version} · {target.stat().st_size} B")


if __name__ == "__main__":
    main()
