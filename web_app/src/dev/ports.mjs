export const portsKey = 'my-home.dev.ports.v3';
const defaults = {
  revision: 0, mqtt: false, bme280: { interval: 10 },
  termost: { interval_: 5, source: 1476411400, target: null, setpoint: 28,
    output: 1946157063, hysteresis: 0.5, mode: 'heat', trigger: null, monitor: [] }
};

export function readPorts() {
  const raw = sessionStorage.getItem(portsKey);
  if (raw !== null) {
    const current = JSON.parse(raw);
    current.termost.interval_ ??= 5;
    return current;
  }
  const state = structuredClone(defaults);
  const previous = JSON.parse(sessionStorage.getItem('my-home.dev.ports.v2'));
  if (previous?.schema === 2) {
    for (const field of Object.keys(state.termost)) {
      if (Object.hasOwn(previous, field)) state.termost[field] = previous[field];
    }
    state.bme280.interval = previous.interval;
  }
  return state;
}

export function portValues(path, state, readings) {
  const common = { ports_revision: state.revision };
  if (path === '/config-mqtt') return { ...common, mqtt:Number(state.mqtt),
    mqtt_server:'broker.example.invalid', mqtt_user:'demo', mqtt_pass:'••••••••', mqtt_topic_on_connect:'demo/status' };
  const { publish, ...settings } = state[path.slice(1)];
  const result = { ...common, ...settings };
  if (path === '/bme280') return { ...result, readings };
  return result;
}

export function decodePorts(path, body, state, ports) {
  const params = new URLSearchParams(body);
  const allowed = new Set(['ports_revision']);
  function get(name) {
    allowed.add(name);
    if (params.getAll(name).length !== 1) throw Error('Неполная форма или повтор поля');
    return params.get(name);
  }
  function flag(name) {
    const value = get(name);
    if (!['0','1'].includes(value)) throw Error('Проверьте переключатель');
    return value === '1';
  }
  function number(name) {
    const value = get(name);
    if (!value.trim() || !Number.isFinite(Number(value))) throw Error('Введите число');
    return Number(value);
  }
  function key(value, kinds, optional = false) {
    if (!value && optional) return null;
    const direction = kinds.includes('command') ? 'out' : 'in';
    const found = ports.filter(p => String(p.key) === value &&
      (!p.direction || p.direction === direction) && (!p.kind || kinds.includes(p.kind)));
    if (found.length !== 1) throw Error('Сигнал недоступен или несовместим. Проверьте выбор.');
    if (found[0].busy && kinds.includes('command')) throw Error('Выход уже использует ReSender.');
    return found[0].key;
  }
  const next = structuredClone(state);
  if (get('ports_revision') !== String(state.revision)) throw Error('Настройки изменились. Обновите страницу.');
  if (path === '/config-mqtt') {
    next.mqtt = flag('mqtt');
  } else if (path === '/bme280') {
    next.bme280.interval = number('interval');
    if (!Number.isSafeInteger(next.bme280.interval) || next.bme280.interval < 1)
      throw Error('Укажите целый интервал от 1 с.');
  } else if (path === '/termost') {
    const t = next.termost;
    t.source = key(get('source'), ['temperature','numeric']);
    t.target = key(get('target'), ['temperature','numeric'], true);
    t.output = key(get('output'), ['command']);
    t.trigger = key(get('trigger'), ['event'], true);
    if (t.target === null) t.setpoint = number('setpoint');
    t.hysteresis = number('hysteresis');
    t.mode = get('mode');
    t.interval_ = number('interval_');
    if (!Number.isSafeInteger(t.interval_) || t.interval_ < 1) throw Error('Check the update interval.');
    if (t.hysteresis < 0 || !['heat','cool'].includes(t.mode)) throw Error('Проверьте режим и гистерезис.');
    const name = params.has('monitor[]') ? 'monitor[]' : 'monitor';
    allowed.add(name);
    const rows = params.getAll(name);
    if (!rows.length) throw Error('Отсутствует таблица сигналов');
    t.monitor = rows.filter(Boolean).map(v => key(v, ['temperature','numeric']));
    if (new Set(t.monitor).size !== t.monitor.length || t.monitor.length > 16)
      throw Error('Выберите до 16 разных сигналов.');
  } else throw Error('Неизвестное устройство');
  for (const name of params.keys()) if (!allowed.has(name)) throw Error('Неизвестное поле формы');
  return next;
}
