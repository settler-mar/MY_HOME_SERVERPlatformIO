"""Check build-time limits without firmware or devices."""
from pathlib import Path
from subprocess import run

root = Path(__file__).resolve().parents[1]
source = '#include "src/module/my_485/custom_limits.h"\n'
enabled = ['MY_485_CUSTOM_MODBUS']

def check(name, flags, body, success=True):
    result = run(['g++', '-std=c++11', '-I.', '-x', 'c++', '-fsyntax-only', '-'] +
                 ['-D' + flag for flag in flags], input=source + body, text=True,
                 capture_output=True, cwd=root)
    assert (result.returncode == 0) == success, (name, result.stderr)
    print('PASS', name)

check('disabled by default', [], '#if MY_485_CUSTOM_MODBUS_ENABLED || defined(MY_485_CUSTOM_MAX_PARAMS)\n#error disabled\n#endif\n')
check('provisional defaults', enabled, 'static_assert(MY_485_CUSTOM_MODBUS_ENABLED && MY_485_CUSTOM_MAX_TEMPLATES==6 && MY_485_CUSTOM_MAX_PARAMS==48 && MY_485_CUSTOM_MAX_DEVICES==16 && MY_485_CUSTOM_QUEUE_DEPTH==4 && MY_485_CUSTOM_MAX_MAP_BYTES==16384,"defaults");\n')
check('build overrides', enabled + ['MY_485_CUSTOM_MAX_TEMPLATES=2', 'MY_485_CUSTOM_MAX_PARAMS=16',
      'MY_485_CUSTOM_MAX_DEVICES=4', 'MY_485_CUSTOM_QUEUE_DEPTH=2', 'MY_485_CUSTOM_MAX_MAP_BYTES=4096'],
      'static_assert(MY_485_CUSTOM_MODBUS_ENABLED && MY_485_CUSTOM_MAX_TEMPLATES==2 && MY_485_CUSTOM_MAX_PARAMS==16 && MY_485_CUSTOM_MAX_DEVICES==4 && MY_485_CUSTOM_QUEUE_DEPTH==2 && MY_485_CUSTOM_MAX_MAP_BYTES==4096,"override");\n')
check('disable precedence', enabled + ['DISABLE_MY_485_CUSTOM_MODBUS', 'MY_485_CUSTOM_MAX_PARAMS=0'],
      'static_assert(!MY_485_CUSTOM_MODBUS_ENABLED,"disabled");\n')
for key, value in [('MAX_TEMPLATES', 256), ('MAX_PARAMS', 64), ('MAX_DEVICES', 17),
                   ('QUEUE_DEPTH', 0), ('MAX_MAP_BYTES', 65536)]:
    check('invalid ' + key, enabled + [f'MY_485_CUSTOM_{key}={value}'], '', False)
for suffix, upper in [('MAX_TEMPLATES', 255), ('MAX_PARAMS', 63), ('MAX_DEVICES', 16),
                      ('QUEUE_DEPTH', 255), ('MAX_MAP_BYTES', 65535)]:
    key = 'MY_485_CUSTOM_' + suffix
    for value in (1, upper):
        check(f'{key}={value}', enabled + [f'{key}={value}'],
              f'static_assert({key}=={value},"boundary");\n')
    for value in (0, -1, upper + 1):
        check(f'reject {key}={value}', enabled + [f'{key}={value}'], '', False)
