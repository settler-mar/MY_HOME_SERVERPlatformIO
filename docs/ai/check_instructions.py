"""Проверка инструкций MY_HOME без сети и записи в проект."""
import re
from pathlib import Path

try:
    import tomllib
except ImportError:
    import tomli as tomllib

ROOT = Path(__file__).resolve().parents[2]
AI = ROOT / "docs/ai"


def check():
    index = ROOT / "AGENTS.md"
    routes = index.read_text(encoding="utf-8")
    team = (AI / "skills/my-home-team/SKILL.md").read_text(encoding="utf-8")
    skills = sorted(AI.glob("skills/*/SKILL.md"))
    profiles = sorted(AI.glob("agents/*.toml")) + sorted(ROOT.glob(".codex/agents/*.toml"))
    names = set()
    links = 0
    errors = []
    for path in [index, *skills]:
        content = path.read_text(encoding="utf-8")
        if path != index:
            header = content.split("---\n", 2)
            if (len(header) != 3 or header[0] or
                    f"name: {path.parent.name}" not in header[1].splitlines() or
                    not re.search(r"^description: \S.+", header[1], re.M)):
                errors.append(f"{path}: проверь заголовок")
            if str(path.relative_to(ROOT)) not in routes:
                errors.append(f"{path}: нет в AGENTS.md")
        for target in re.findall(r"\]\(([^)]+)\)", content):
            if "://" in target or target.startswith("#"):
                continue
            links += 1
            if not (path.parent / target.split("#")[0]).is_file():
                errors.append(f"{path}: нет файла {target}")
    for path in profiles:
        data = tomllib.loads(path.read_text(encoding="utf-8"))
        if data.get("name") != path.stem or path.stem in names:
            errors.append(f"{path}: проверь имя роли")
        names.add(path.stem)
        if not data.get("description") or not data.get("developer_instructions"):
            errors.append(f"{path}: нет описания или инструкций")
        if str(path.relative_to(ROOT)) not in team and f"](../../agents/{path.name})" not in team:
            errors.append(f"{path}: нет в my-home-team")
    for target in re.findall(r"`([^`\n]+\.toml)`", team):
        if not (ROOT / target).is_file():
            errors.append(f"Нет профиля {target}")
    if errors:
        raise SystemExit("\n".join(errors))
    print(f"Проверено навыков — {len(skills)}, ролей — {len(names)}, ссылок — {links}.")


if __name__ == "__main__":
    check()
