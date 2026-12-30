"""Проверка типов адресов во всех модулях и обмена с ArduinoJson на ПК. Сеть не нужна."""
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
MODULES = ROOT / 'src/module'
JSON = ROOT / '.pio/libdeps/industrial_panel_eth01/ArduinoJson/src'
# В этих полях могут быть числа, имена экранов, адреса для ping или коды без префикса.
SPECIAL = {
    'pid.h': {'pid_temp_in_v'},
    'screen.h': {'btn', 'cmdStr'},
    'watch_dog.h': {'task'},
    'one-wire/ds18b20.h': {'local_name'},
    'one-wire/ds2408.h': {'local_name'},
    'one-wire/ds2450.h': {'local_name'},
    'reSender/base.h': {'addr', 'addr_out', 'if_v1', 'if_v2'},
    'reSender/control.h': {'feedback', 'next', 'error'},
    'reSender/diferent.h': {'input2', 'out_left', 'out_right'},
    'reSender/interrupts.h': {'values_in', 'values_out'},
    'reSender/logic.h': {'input2'},
    'reSender/tds.h': {'temp_addr'},
}
PREFIXES = {'ha_mqtt_prefix', 'mqtt_zone_prefix', 'mqtt_prefix'}
ADDRESS = re.compile(r'(?:^|_)(?:addr|adr|addrs|address|mqtt)(?:$|_)')
# Просматриваем тела классов без препроцессора. Пропускаем комментарии, литералы и методы.
TOKENS = re.compile(
    r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|'
    r'(?P<record>\b(?:class|struct)\s+\w+[^{};()]*\{)|'
    r'(?P<brace>[{}])|'
    r'\b(?P<kind>String|SignalAddress|SignalSource)\s+'
    r'(?P<names>\w+(?:\s*,\s*\w+)*)\s*(?=[\[;=])', re.S)


def check_fields():
    paths = sorted(MODULES.rglob('*.h'))
    errors = []
    covered = set()
    for path in paths:
        module = path.relative_to(MODULES).as_posix()
        source = path.read_text()
        scopes = []
        for token in TOKENS.finditer(source):
            if token['record'] or token['brace'] == '{':
                scopes.append(bool(token['record']))
            elif token['brace'] == '}' and scopes:
                scopes.pop()
            elif token['kind'] and scopes and scopes[-1]:
                for name in map(str.strip, token['names'].split(',')):
                    if name not in SPECIAL.get(module, set()) and (
                            name in PREFIXES or not ADDRESS.search(name)):
                        continue
                    covered.add((module, name))
                    if token['kind'] == 'String':
                        line = source.count('\n', 0, token.start()) + 1
                        errors.append(f'{module}:{line} поле {name} осталось строкой')
    for module, names in SPECIAL.items():
        for name in names:
            if (module, name) not in covered:
                errors.append(f'{module} не найдено поле {name}')
    if errors:
        raise AssertionError('\n'.join(errors))
    print(f'Заголовков {len(paths)}, полей адресов {len(covered)} в {len({m for m, _ in covered})} файлах.')


if __name__ == '__main__':
    check_fields()
    with TemporaryDirectory() as folder:
        test = Path(folder) / 'address'
        for flags in ([], ['-DLOCAL_ADDRESS_ID'], ['-DLOCAL_ADDRESS_ID', '-DCOMPARE_LOCAL_ADDRESS']):
            subprocess.run(['g++', '-std=c++11', '-I', ROOT / 'src/base', '-I', JSON, *flags,
                            Path(__file__).with_suffix('.cpp'), '-o', test], check=True)
            subprocess.run([test], check=True, timeout=10)
            print('Пройдено', ' '.join(flags) or 'без кеша ID')
