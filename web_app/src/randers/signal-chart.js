import ws from '../ws.js'
import { drawHistory } from '../history.mjs'
import { plottable, record, trimHistory } from '../signal-history.mjs'

const colors = ['#085ca1', '#aa3f00', '#007462', '#863b93', '#994361', '#395a16'];
const patterns = [[], [7, 3], [2, 3], [8, 3, 2, 3]];
const clock = time => new Date(time).toLocaleTimeString('ru-RU');
const name = node => [node.title, node.address, node.unit].filter(Boolean).join(' · ');

export function signalChart(results, available) {
  const panel = document.createElement('div');
  panel.className = 'signal-chart';
  panel.hidden = true;
  results.before(panel);
  panel.innerHTML = `
    <div class="tools"><strong>График · 60 с</strong>
      <button type="button">Пауза</button><button type="button">Закрыть график</button>
    </div>
    <p role="status"></p>
    <div class="tools">
      <input type="search" placeholder="Адрес или название" aria-label="Поиск канала">
      <select aria-label="Канал"></select><button type="button">Добавить</button>
    </div>
    <p><small>Последнее значение за секунду. Короткие импульсы могут пропасть. Пауза останавливает запись.</small></p>
    <div class="tracks"></div>`;
  const [pause, back, add] = panel.querySelectorAll('button');
  const search = panel.querySelector('input');
  const select = panel.querySelector('select');
  const status = panel.querySelector('p');
  const tracks = panel.querySelector('.tracks');
  const channels = new Map();
  const groups = new Map();
  let catalog, timer, trigger, paused, serial, session, gap;

  function choices() {
    const query = search.value.trim().toLowerCase();
    select.replaceChildren();
    for (const node of catalog.values()) {
      if (channels.has(node.address) || !name(node).toLowerCase().includes(query)) continue;
      select.add(new Option(name(node), node.address));
    }
    add.disabled = select.disabled = !select.length;
    if (!select.length) select.add(new Option('Нет доступных каналов', ''));
  }

  function receive(code, value, time, epoch) {
    if (paused) return;
    const channel = channels.get('l' + code);
    if (channel) record(channel, time, value, epoch);
  }

  function update() {
    const online = ws.ws?.readyState === WebSocket.OPEN;
    const now = paused || Date.now();
    if (!online || session !== ws.session) gap = true;
    session = ws.session;
    status.textContent = [paused && 'Пауза ' + clock(now), online ? 'Есть связь' : 'Нет связи',
      gap && 'Был разрыв связи', channels.size ? 'Каналов ' + channels.size : 'Добавьте канал'].filter(Boolean).join(' · ');
    for (const channel of channels.values()) {
      trimHistory(channel, now);
      const last = channel.last;
      const stale = !online || channel.epoch !== session || now - last?.time > 30000;
      channel.reading.textContent = channel.invalid ? 'Нет числовых данных' : !last ? 'Нет данных' :
        [last.value + ' ' + channel.node.unit, channel.raw !== last.value && 'Получено ' + channel.raw, clock(last.time), stale && 'Устарело'].filter(Boolean).join(' · ');
    }
    for (const group of groups.values()) {
      const series = group.channels.filter(c => !c.hidden);
      group.canvas.hidden = !series.length;
      if (series.length) drawHistory(group.canvas, [], now, series, 0, group.unit,
        { seconds: 60, discrete: group.discrete, paused: !!paused });
    }
  }

  function layout() {
    groups.clear();
    tracks.replaceChildren();
    for (const channel of channels.values()) {
      const { node, discrete } = channel;
      const key = discrete ? node.address : ':' + node.unit;
      if (!groups.has(key)) {
        const block = document.createElement('div');
        const canvas = document.createElement('canvas');
        block.append(canvas);
        tracks.append(block);
        groups.set(key, { block, canvas, channels: [], unit: discrete ? '' : node.unit, discrete });
      }
      const group = groups.get(key);
      group.channels.push(channel);
      group.canvas.before(channel.row);
    }
    choices();
    update();
  }

  function include(node) {
    if (!node || channels.has(node.address)) return;
    const index = serial++;
    const row = document.createElement('div');
    row.className = 'tools';
    row.innerHTML = '<strong></strong><span></span><button type="button">Скрыть</button><button type="button">Удалить</button>';
    const [title, reading, toggle, remove] = row.children;
    const discrete = /\.(didgi|digital)$/.test(node.type);
    const channel = { node, row, reading, discrete, segment: 0, samples: [], label: index + 1,
      color: colors[index % colors.length], dash: patterns[index % patterns.length] };
    title.textContent = channel.label + ' · ' + name(node) + (discrete ? ' · 0/1' : '');
    title.style.color = channel.color;
    toggle.onclick = () => {
      channel.hidden = !channel.hidden;
      toggle.textContent = channel.hidden ? 'Показать' : 'Скрыть';
      update();
    };
    remove.onclick = () => {
      channels.delete(node.address);
      layout();
    };
    channels.set(node.address, channel);
    const code = node.address.slice(1);
    if (!paused && ws.received[code] != null)
      receive(code, ws.values[code], ws.received[code], ws.session);
    layout();
  }

  function open(node, from) {
    trigger = from;
    if (panel.hidden) {
      panel.hidden = false;
      serial = paused = 0;
      gap = false;
      session = ws.session;
      search.value = '';
      pause.textContent = 'Пауза';
      catalog = new Map(available().map(item => [item.address, item]));
      ws.listeners.add(receive);
      window.addEventListener('pagehide', close);
      timer = setInterval(update, 1000);
    }
    include(catalog.get(node.address));
    panel.scrollIntoView({ block: 'start' });
    pause.focus({ preventScroll: true });
  }

  function close() {
    clearInterval(timer);
    ws.listeners.delete(receive);
    window.removeEventListener('pagehide', close);
    channels.clear();
    groups.clear();
    catalog = trigger = null;
    tracks.replaceChildren();
    select.replaceChildren();
    panel.hidden = true;
  }

  pause.onclick = () => {
    if (paused) {
      for (const channel of channels.values()) channel.segment++;
      paused = 0;
    } else paused = Date.now();
    pause.textContent = paused ? 'Продолжить' : 'Пауза';
    update();
  };
  back.onclick = () => {
    const from = trigger;
    close();
    if (from?.isConnected) from.focus();
  };
  search.oninput = choices;
  add.onclick = () => include(catalog.get(select.value));
  return { open, close, plottable };
}
