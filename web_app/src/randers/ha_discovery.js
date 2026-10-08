import { getPost } from '../ajax.js'

const COMPONENTS = [
  ['sensor',         'Sensor'],
  ['binary_sensor',  'Binary sensor'],
  ['switch',         'Switch'],
  ['button',         'Button'],
  ['cover',          'Cover'],
  ['light',          'Light'],
  ['climate',        'Climate'],
  ['number',         'Number'],
  ['select',         'Select'],
  ['text',           'Text']
]

const TARGETS = [
  ['path',         'Сущность'],
  ['device',       'Устройство'],
  ['device_paths', 'Часть устройства']
]

const GROUPS = [
  ['esp',      'Плата ESP'],
  ['separate', 'Отдельное'],
  ['custom',   'Объединить…']
]

function customGroupId(name) {
  let hash = 2166136261;
  for (let i = 0; i < name.length; i++) {
    hash ^= name.charCodeAt(i);
    hash = Math.imul(hash, 16777619);
  }
  return 'group_' + (hash >>> 0).toString(16).padStart(8, '0');
}

function el(tag, cls, text) {
  let n = document.createElement(tag);
  if (cls) n.className = cls;
  if (text != null) n.innerText = text;
  return n;
}

function requestJson(url, data, method, cb, err) {
  getPost(url, data || '', (text) => {
    try { cb(JSON.parse(text)); } catch (e) { err && err(); }
  }, method || 'GET', err);
}

function detectDeviceCode(v) {
  if (v.code) return v.code;
  for (let item of (v.data || [])) {
    if (!item || !item.code) continue;
    let dot = item.code.indexOf('.');
    if (dot > 0) return item.code.substr(0, dot);
  }
  return v.title || '';
}

function flattenValues(items, parentCode, parentTitle, out) {
  out = out || [];
  for (let v of (items || [])) {
    if (Array.isArray(v.data)) {
      let deviceCode = detectDeviceCode(v);
      let dev = {
        isDevice: true,
        code: deviceCode,
        title: v.title || v.code || '',
        children: []
      };
      flattenValues(v.data, dev.code, dev.title, dev.children);
      out.push(dev);

      let columnGroups = {};
      for (let child of dev.children) {
        if (child.column === undefined || child.column === null || child.column === '') continue;
        let column = String(child.column);
        if (!columnGroups[column]) columnGroups[column] = [];
        columnGroups[column].push(child);
      }
      for (let column in columnGroups) {
        let titleIndex = isNaN(parseInt(column)) ? column : String(parseInt(column) + 1);
        out.push({
          isDevice: true,
          isVirtual: true,
          code: dev.code + '.' + column,
          title: dev.title + ' #' + titleIndex,
          children: columnGroups[column]
        });
      }

      for (let child of dev.children) out.push(child);
    } else {
      out.push({
        isDevice: false,
        code: v.code || '',
        title: v.title || v.code || '',
        type: v.type || '',
        val: v.val,
        mqtt: v.mqtt || '',
        column: v.column,
        row: v.row,
        parent: parentCode || '',
        parentTitle: parentTitle || ''
      });
    }
  }
  return out;
}

function buildSelect(options, value, cls) {
  let s = document.createElement('select');
  if (cls) s.className = cls;
  for (let [val, label] of options) {
    let o = document.createElement('option');
    o.value = val;
    o.innerText = label;
    if (val === value) o.selected = true;
    s.appendChild(o);
  }
  return s;
}

function makeButton(text, cls, onclick) {
  let b = document.createElement('button');
  b.type = 'button';
  b.className = cls || '';
  b.innerText = text;
  b.onclick = onclick;
  return b;
}

function inferComponent(v) {
  const type  = (v.type || '').toLowerCase();          // "in.analog", "out.text", "in.binary", …
  const code  = (v.code || '').toLowerCase();
  const title = (v.title || '').toLowerCase();
  // Last segment of the dotted code is the most descriptive (e.g. "my_485.1.relay" → "relay").
  const tail  = code.split(/[./:]/).pop() || '';
  const haystack = title + ' ' + tail + ' ' + code;

  const has = (re) => re.test(haystack);

  // --- Hard signals from the backend type field ---
  if (/\b(bool|binary)\b/.test(type)) {
    // in.binary → read-only on/off, out.binary → controllable
    if (type.startsWith('out')) return 'switch';
    return 'binary_sensor';
  }
  if (type.indexOf('switch') >= 0) return 'switch';
  if (type.indexOf('button') >= 0) return 'button';
  if (type.indexOf('cover')  >= 0) return 'cover';
  if (type.indexOf('light')  >= 0) return 'light';

  // --- Code / title tokens: writable actuators first ---
  if (has(/\b(button|btn|press|trigger)\b/))                                return 'button';
  if (has(/\b(cover|curtain|blind|roller|shutter|жалюз|штор)/))             return 'cover';
  if (has(/\b(light|lamp|led|bulb|dimer|dimmer|свет|лампа)/))               return 'light';
  if (has(/\b(relay|switch|socket|outlet|plug|розетк|реле|выключател)/))    return 'switch';
  if (has(/\b(valve|motor|pump|fan|heater|клапан|насос|вентил)/))           return 'switch';

  // --- Read-only binary signals ---
  if (has(/\b(online|available|connected|motion|presence|contact|leak|door|window|smoke|flood|open|closed|opened)/))
    return 'binary_sensor';

  // --- Writable text/number inputs ---
  if (type.startsWith('out.analog') || type.startsWith('out.number')) return 'number';
  if (type.startsWith('out.text')) {
    // out.text with on/off-y name is probably a switch; otherwise text input
    if (has(/\b(mode|state)\b/)) return 'select';
    return 'text';
  }

  // --- Numeric sensors (default) ---
  return 'sensor';
}

// parse "paths" field — may be legacy CSV ("status, mode") or JSON array of {path, component}
function parsePaths(raw) {
  if (!raw) return [];
  if (Array.isArray(raw)) return raw;
  if (typeof raw === 'string') {
    let s = raw.trim();
    if (s.startsWith('[')) {
      try { let j = JSON.parse(s); if (Array.isArray(j)) return j; } catch(e) {}
    }
    return s.split(',').map(x => x.trim()).filter(Boolean).map(p => ({path: p, component: 'sensor'}));
  }
  return [];
}

function publicationKey(pub) {
  return (pub.target || 'path') + ':' + (pub.code || '').trim();
}

export function render_ha_discovery(pageName, data, values, url) {
  let state = Object.assign({
    enabled: false,
    prefix: 'homeassistant',
    mqtt_connected: false,
    publications: []
  }, values || {});

  let flatValues = [];
  let deviceMap = {};
  let pathMap = {};

  let wrapper = el('div', 'ha-discovery');

  // ---- Pills bar ----
  let bar = el('div', 'ha-bar');
  wrapper.appendChild(bar);
  let pillMqtt = el('span', 'ha-pill');
  let pillDisco = el('span', 'ha-pill');
  let pillCount = el('span', 'ha-pill');
  bar.appendChild(pillMqtt); bar.appendChild(pillDisco); bar.appendChild(pillCount);

  function updatePills() {
    pillMqtt.className = 'ha-pill ' + (state.mqtt_connected ? 'is-ok' : 'is-off');
    pillMqtt.innerText = 'MQTT: ' + (state.mqtt_connected ? 'подключён' : 'нет связи');
    pillDisco.className = 'ha-pill ' + (state.enabled ? 'is-ok' : 'is-off');
    pillDisco.innerText = 'Discovery: ' + (state.enabled ? 'вкл' : 'выкл');
    let total = state.publications.length;
    let on = state.publications.filter(p => p.enabled).length;
    pillCount.className = 'ha-pill ' + (on ? 'is-ok' : 'is-off');
    pillCount.innerText = 'Публикаций: ' + on + ' / ' + total;
  }

  // ---- Settings row ----
  let settings = el('section', 'ha-panel ha-settings');
  wrapper.appendChild(settings);
  let settingsRow = el('div', 'ha-settings__row');
  settings.appendChild(settingsRow);

  let enabledWrap = el('label', 'ha-field');
  enabledWrap.appendChild(el('span', 'ha-field__label', 'Discovery'));
  let enabledSel = buildSelect([['1','Включено'],['0','Выключено']], state.enabled ? '1' : '0');
  enabledWrap.appendChild(enabledSel);
  settingsRow.appendChild(enabledWrap);

  let prefixWrap = el('label', 'ha-field');
  prefixWrap.appendChild(el('span', 'ha-field__label', 'MQTT префикс'));
  let prefixInp = document.createElement('input');
  prefixInp.value = state.prefix || 'homeassistant';
  prefixInp.placeholder = 'homeassistant';
  prefixWrap.appendChild(prefixInp);
  settingsRow.appendChild(prefixWrap);

  let actions = el('div', 'ha-actions');
  settings.appendChild(actions);
  actions.appendChild(makeButton('Сохранить', 'ha-button is-primary', () => savePublications()));
  actions.appendChild(makeButton('Опубликовать повторно', 'ha-button is-secondary', () => sendCommand({command: 1})));
  let message = el('div', 'ha-message');
  settings.appendChild(message);

  // ---- Publications table ----
  let pubPanel = el('section', 'ha-panel');
  wrapper.appendChild(pubPanel);
  pubPanel.appendChild(el('div', 'ha-panel__title', 'Публикации'));
  pubPanel.appendChild(el('div', 'ha-panel__note',
    'Выберите источник и устройство HA. Чтобы собрать значения из разных модулей вместе, выберите «Объединить…» и укажите им одинаковое имя группы.'
  ));

  let valuesDatalist = document.createElement('datalist');
  valuesDatalist.id = 'ha-values-list';
  pubPanel.appendChild(valuesDatalist);
  let devicesDatalist = document.createElement('datalist');
  devicesDatalist.id = 'ha-devices-list';
  pubPanel.appendChild(devicesDatalist);
  let groupsDatalist = document.createElement('datalist');
  groupsDatalist.id = 'ha-groups-list';
  pubPanel.appendChild(groupsDatalist);
  let pubHint = el('div', 'ha-inline-note');
  pubHint.style.display = 'none';
  pubPanel.appendChild(pubHint);

  let table = document.createElement('table');
  table.className = 'ha-pub-table';
  table.innerHTML =
    '<thead><tr>' +
    '<th class="col-num">#</th>' +
    '<th class="col-act"></th>' +
    '<th class="col-target">Цель</th>' +
    '<th class="col-group">HA устройство</th>' +
    '<th class="col-code">Код</th>' +
    '<th class="col-name">Имя</th>' +
    '<th class="col-comp">Компонент</th>' +
    '<th class="col-prev">Текущее</th>' +
    '<th class="col-on">Вкл.</th>' +
    '</tr></thead>';
  let tbody = document.createElement('tbody');
  table.appendChild(tbody);
  pubPanel.appendChild(table);

  // Prominent Save bar right under the publications table so it's obvious how
  // to persist changes.
  let saveBar = el('div', 'ha-pub-save');
  pubPanel.appendChild(saveBar);
  let saveBarBtn = makeButton('💾 Сохранить публикации', 'ha-button is-primary ha-pub-save__btn',
    () => savePublications());
  saveBar.appendChild(saveBarBtn);
  let saveBarHint = el('span', 'ha-pub-save__hint', 'Изменения не сохраняются автоматически');
  saveBar.appendChild(saveBarHint);

  function previewFor(target, code, pathsArr) {
    if (!code) return '—';
    if (target === 'path') {
      let p = pathMap[code];
      return p ? (p.val === '' || p.val == null ? '∅' : String(p.val)) : '?';
    }
    if (target === 'device') {
      let d = deviceMap[code];
      return d ? (d.children.length + ' путей') : '?';
    }
    if (target === 'device_paths') {
      let d = deviceMap[code];
      if (!d) return '?';
      return (pathsArr || []).length + ' / ' + d.children.length;
    }
    return '—';
  }

  function makeRow(pub) {
    pub = pub || { target: 'path', code: '', paths: [], name: '', component: 'sensor', group: 'separate', enabled: true };
    let pathsState = parsePaths(pub.paths);

    let tr = document.createElement('tr');
    tr.className = 'pub-row';
    tbody.appendChild(tr);

    // sub-row for device_paths child picker
    let subTr = document.createElement('tr');
    subTr.className = 'pub-sub';
    subTr.style.display = 'none';
    let subTd = document.createElement('td');
    subTd.colSpan = 9;
    subTd.className = 'pub-sub__cell';
    subTr.appendChild(subTd);
    tbody.appendChild(subTr);

    let tdNum = el('td', 'col-num'); tr.appendChild(tdNum);

    let tdAct = el('td', 'col-act');
    let delBtn = el('span', 'del', '×');
    delBtn.title = 'удалить строку';
    delBtn.onclick = () => { tr.remove(); subTr.remove(); renumber(); syncState(); };
    tdAct.appendChild(delBtn);
    tr.appendChild(tdAct);

    let tdTarget = el('td', 'col-target');
    let targetSel = buildSelect(TARGETS, pub.target || 'path');
    tdTarget.appendChild(targetSel);
    tr.appendChild(tdTarget);

    let tdGroup = el('td', 'col-group');
    let groupSel = buildSelect(GROUPS, pub.group || 'esp');
    tdGroup.appendChild(groupSel);
    let groupNameInp = document.createElement('input');
    groupNameInp.className = 'ha-group-name';
    groupNameInp.setAttribute('list', 'ha-groups-list');
    groupNameInp.placeholder = 'Имя общего устройства';
    groupNameInp.value = pub.group_name || '';
    tdGroup.appendChild(groupNameInp);
    tr.appendChild(tdGroup);

    let tdCode = el('td', 'col-code');
    let codeInp = document.createElement('input');
    codeInp.value = pub.code || '';
    codeInp.placeholder = 'напр. my_485';
    tdCode.appendChild(codeInp);
    // "configure paths" chip beside code
    let openSubBtn = el('button', 'pub-sub__toggle', '⚙ пути');
    openSubBtn.type = 'button';
    openSubBtn.style.display = 'none';
    openSubBtn.onclick = () => {
      let open = subTr.style.display !== 'none';
      subTr.style.display = open ? 'none' : '';
      openSubBtn.classList.toggle('is-open', !open);
    };
    tdCode.appendChild(openSubBtn);
    tr.appendChild(tdCode);

    let tdName = el('td', 'col-name');
    let nameInp = document.createElement('input');
    nameInp.value = pub.name || '';
    nameInp.placeholder = 'имя в HA';
    tdName.appendChild(nameInp);
    tr.appendChild(tdName);

    let tdComp = el('td', 'col-comp');
    let compSel = buildSelect(COMPONENTS, pub.component || 'sensor');
    compSel.disabled = (pub.target || 'path') !== 'path';
    tdComp.appendChild(compSel);
    tr.appendChild(tdComp);

    let tdPrev = el('td', 'col-prev ha-preview'); tr.appendChild(tdPrev);

    let tdOn = el('td', 'col-on');
    let onInp = document.createElement('input');
    onInp.type = 'checkbox';
    onInp.className = 'ha-toggle';
    onInp.checked = pub.enabled !== false;
    tdOn.appendChild(onInp);
    tr.appendChild(tdOn);

    function renderSub() {
      subTd.innerHTML = '';
      let dev = deviceMap[codeInp.value];
      if (!dev) {
        subTd.appendChild(el('div', 'pub-sub__empty', 'Укажите код существующего устройства, затем выберите пути.'));
        return;
      }
      subTd.appendChild(el('div', 'pub-sub__title', 'Пути устройства «' + dev.title + '»'));
      let head = el('div', 'pub-sub__head');
      head.appendChild(el('span', 'pub-sub__hcol pub-sub__hcol-chk', '✓'));
      head.appendChild(el('span', 'pub-sub__hcol pub-sub__hcol-path', 'Путь'));
      head.appendChild(el('span', 'pub-sub__hcol pub-sub__hcol-val', 'Значение'));
      head.appendChild(el('span', 'pub-sub__hcol pub-sub__hcol-comp', 'Компонент'));
      subTd.appendChild(head);

      for (let child of dev.children) {
        let existing = pathsState.find(p => p.path === child.code || p.path === shortCode(child, dev));
        let row = el('div', 'pub-sub__row');
        let cb = document.createElement('input');
        cb.type = 'checkbox';
        cb.checked = !!existing;
        let csel = buildSelect(COMPONENTS, (existing && existing.component) || inferComponent(child));
        csel.disabled = !cb.checked;
        let short = shortCode(child, dev);

        row.appendChild(cb);
        let pathCell = el('div', 'pub-sub__path');
        pathCell.appendChild(el('div', 'pub-sub__path-title', child.title || short));
        pathCell.appendChild(el('div', 'ha-code', short));
        row.appendChild(pathCell);
        row.appendChild(el('div', 'pub-sub__val', child.val === '' || child.val == null ? '—' : String(child.val)));
        let compWrap = el('div', 'pub-sub__comp');
        compWrap.appendChild(csel);
        row.appendChild(compWrap);
        subTd.appendChild(row);

        function sync() {
          csel.disabled = !cb.checked;
          pathsState = pathsState.filter(p => p.path !== short);
          if (cb.checked) pathsState.push({path: short, component: csel.value});
          refreshPreview();
          syncState();
        }
        cb.onchange = sync;
        csel.onchange = sync;
      }
    }

    function shortCode(child, dev) {
      // path relative to device code prefix if applicable
      let full = child.code || '';
      let devCode = dev.code || '';
      if (devCode && full.indexOf(devCode + '.') === 0) return full.substr(devCode.length + 1);
      return full;
    }

    function applyTargetUI() {
      let t = targetSel.value;
      tr.setAttribute('data-target', t);
      codeInp.setAttribute('list', t === 'path' ? 'ha-values-list' : 'ha-devices-list');
      let showSub = (t === 'device_paths');
      compSel.disabled = t !== 'path';
      openSubBtn.style.display = showSub ? '' : 'none';
      if (!showSub) {
        subTr.style.display = 'none';
        openSubBtn.classList.remove('is-open');
      }
      // for `device` the component field is less meaningful but harmless; show anyway
    }
    function applyGroupUI() {
      groupNameInp.style.display = groupSel.value === 'custom' ? '' : 'none';
    }
    function refreshPreview() {
      tdPrev.innerText = previewFor(targetSel.value, codeInp.value, pathsState);
      let dev = deviceMap[codeInp.value];
      if (targetSel.value === 'device_paths' && dev) {
        openSubBtn.innerText = '⚙ ' + pathsState.length + '/' + dev.children.length;
      } else if (targetSel.value === 'device_paths') {
        openSubBtn.innerText = '⚙ пути';
      }
    }
    function onChanged() {
      applyTargetUI();
      applyGroupUI();
      renderSub();
      refreshPreview();
      syncState();
    }
    targetSel.onchange = onChanged;
    codeInp.oninput = onChanged;
    nameInp.oninput = syncState;
    compSel.onchange = syncState;
    groupSel.onchange = onChanged;
    groupNameInp.oninput = syncState;
    onInp.onchange = syncState;

    tr._read = () => {
      let groupName = groupSel.value === 'custom' ? groupNameInp.value.trim() : '';
      return {
        target: targetSel.value,
        code: codeInp.value.trim(),
        paths: targetSel.value === 'device_paths' ? pathsState : [],
        name: nameInp.value.trim(),
        component: compSel.value,
        group: groupSel.value,
        group_name: groupName,
        group_id: groupName ? customGroupId(groupName) : '',
        mqtt: pathMap[codeInp.value.trim()] ? pathMap[codeInp.value.trim()].mqtt : (pub.mqtt || ''),
        enabled: onInp.checked
      };
    };
    tr._isBlank = () => !codeInp.value.trim() && !nameInp.value.trim() && pathsState.length === 0;
    tr._refresh = () => { applyTargetUI(); applyGroupUI(); renderSub(); refreshPreview(); };
    tr._focus = () => {
      tr.classList.add('is-highlighted');
      tr.scrollIntoView({behavior: 'smooth', block: 'center'});
      codeInp.focus();
      setTimeout(() => tr.classList.remove('is-highlighted'), 1600);
    };

    applyTargetUI();
    applyGroupUI();
    renderSub();
    refreshPreview();
    return tr;
  }

  function renumber() {
    let rows = tbody.querySelectorAll('tr.pub-row');
    rows.forEach((r, i) => r.querySelector('.col-num').innerText = (i + 1));
  }

  function ensureBlankTail() {
    let rows = Array.from(tbody.querySelectorAll('tr.pub-row'));
    let last = rows[rows.length - 1];
    if (!last || !last._isBlank()) makeRow();
    renumber();
  }

  function syncState() {
    ensureBlankTail();
    state.publications = readPublications();
    updatePills();
    rebuildGroupDatalist();
    refreshTreeBadges();
    renderConflicts();
  }

  function readPublications() {
    let out = [];
    let seen = {};
    for (let tr of tbody.querySelectorAll('tr.pub-row')) {
      if (tr._isBlank()) continue;
      let pub = tr._read();
      let key = publicationKey(pub);
      if (!pub.code || seen[key]) continue;
      seen[key] = true;
      out.push(pub);
    }
    return out;
  }

  function renderPublications() {
    tbody.innerHTML = '';
    let seen = {};
    for (let pub of (state.publications || [])) {
      let key = publicationKey(pub);
      if (!pub.code || seen[key]) continue;
      seen[key] = true;
      makeRow(pub);
    }
    makeRow();
    renumber();
  }

  function findPublicationRow(target, code) {
    let key = publicationKey({target, code});
    for (let tr of tbody.querySelectorAll('tr.pub-row')) {
      if (tr._isBlank()) continue;
      if (publicationKey(tr._read()) === key) return tr;
    }
    return null;
  }

  function showPubHint(text) {
    pubHint.innerText = text;
    pubHint.style.display = '';
    clearTimeout(pubHint._timer);
    pubHint._timer = setTimeout(() => pubHint.style.display = 'none', 2500);
  }

  function rebuildDatalists() {
    valuesDatalist.innerHTML = '';
    devicesDatalist.innerHTML = '';
    for (let v of flatValues) {
      let o = document.createElement('option');
      o.value = v.code;
      o.label = v.title + (v.isDevice ? ' (устройство)' : (v.parentTitle ? ' · ' + v.parentTitle : ''));
      if (v.isDevice) devicesDatalist.appendChild(o);
      else valuesDatalist.appendChild(o);
    }
  }

  function rebuildGroupDatalist() {
    groupsDatalist.innerHTML = '';
    let names = {};
    for (let pub of (state.publications || [])) {
      if (pub.group !== 'custom' || !pub.group_name || names[pub.group_name]) continue;
      names[pub.group_name] = true;
      let option = document.createElement('option');
      option.value = pub.group_name;
      groupsDatalist.appendChild(option);
    }
  }

  // ---- Conflicts panel ----
  let conflictsPanel = el('section', 'ha-panel ha-conflicts');
  conflictsPanel.style.display = 'none';
  wrapper.appendChild(conflictsPanel);
  conflictsPanel.appendChild(el('div', 'ha-panel__title', 'Конфликты публикаций'));
  conflictsPanel.appendChild(el('div', 'ha-panel__note',
    'Если одна сущность попадает в HA дважды (устройство целиком + отдельный путь из него, дубль, …) — здесь предложение, как это починить.'
  ));
  let conflictsWrap = el('div', 'ha-conflicts__list');
  conflictsPanel.appendChild(conflictsWrap);

  // ---- Values browser (tree) ----
  let valuesPanel = el('section', 'ha-panel');
  wrapper.appendChild(valuesPanel);
  valuesPanel.appendChild(el('div', 'ha-panel__title', 'Доступные значения устройства'));
  valuesPanel.appendChild(el('div', 'ha-panel__note',
    'Снимок /values. Кнопкой «＋» строка попадёт в публикации; у устройств разворачиваются внутренние пути.'
  ));
  let valuesWrap = el('div', 'ha-tree loading');
  valuesPanel.appendChild(valuesWrap);

  // ---- Coverage / conflict logic ----
  // Returns the list of publication rows that already cover a given value code.
  // Each entry: {tr, kind: 'direct'|'device'|'device_paths_selected'|'device_paths_unselected'}
  function coverageFor(code) {
    if (!code) return [];
    let out = [];
    for (let tr of tbody.querySelectorAll('tr.pub-row')) {
      if (tr._isBlank()) continue;
      let p = tr._read();
      if (!p.code) continue;
      if (p.target === 'path') {
        if (p.code === code) out.push({tr, kind: 'direct'});
        continue;
      }
      // device / device_paths rules: code must match the device prefix
      let isMatch = (p.code === code) || code.indexOf(p.code + '.') === 0;
      if (!isMatch) continue;
      if (p.target === 'device') {
        out.push({tr, kind: 'device'});
      } else if (p.target === 'device_paths') {
        // short code relative to device
        let short = (p.code && code.indexOf(p.code + '.') === 0) ? code.substring(p.code.length + 1) : code;
        let selected = (p.paths || []).some(pp => pp.path === short || pp.path === code);
        out.push({tr, kind: selected ? 'device_paths_selected' : 'device_paths_unselected'});
      }
    }
    return out;
  }

  // Walks every publication pair-wise, surfaces overlaps the user should resolve.
  // Returns an array of {severity, text, actions: [{label, onclick}]}
  function detectConflicts() {
    let rows = Array.from(tbody.querySelectorAll('tr.pub-row'))
      .filter(tr => !tr._isBlank())
      .map(tr => ({tr, p: tr._read()}));
    let conflicts = [];

    // 1) Duplicate (code, target) pairs
    let seen = {};
    for (let r of rows) {
      let key = r.p.target + '|' + r.p.code;
      (seen[key] = seen[key] || []).push(r);
    }
    for (let key in seen) {
      if (seen[key].length < 2) continue;
      let dups = seen[key];
      let keep = dups[0], rest = dups.slice(1);
      conflicts.push({
        text: 'Дубль: ' + dups.length + ' строки с одинаковой целью и кодом «' + dups[0].p.code + '».',
        actions: [
          { label: 'Удалить ' + rest.length + ' дубль(я)', onclick: () => {
            for (let d of rest) { d.tr.nextSibling?.remove(); d.tr.remove(); }
            renumber(); syncState();
          }},
          { label: 'Показать', onclick: () => keep.tr._focus() }
        ]
      });
    }

    // 2) Overlapping path vs device / device_paths from the same prefix
    for (let i = 0; i < rows.length; i++) {
      let a = rows[i];
      if (a.p.target !== 'path') continue;
      for (let j = 0; j < rows.length; j++) {
        if (i === j) continue;
        let b = rows[j];
        if (b.p.target !== 'device' && b.p.target !== 'device_paths') continue;
        let covered = (a.p.code === b.p.code) || a.p.code.indexOf(b.p.code + '.') === 0;
        if (!covered) continue;
        if (b.p.target === 'device_paths') {
          let short = (a.p.code.indexOf(b.p.code + '.') === 0) ? a.p.code.substring(b.p.code.length + 1) : a.p.code;
          let inside = (b.p.paths || []).some(pp => pp.path === short || pp.path === a.p.code);
          if (!inside) continue;  // not a conflict: path is NOT in device_paths selection
        }
        conflicts.push({
          text: 'Путь «' + a.p.code + '» уже входит в ' +
                (b.p.target === 'device' ? 'устройство' : 'выбранные пути устройства') +
                ' «' + b.p.code + '». HA получит сущность дважды.',
          actions: [
            { label: 'Удалить этот путь', onclick: () => {
              a.tr.nextSibling?.remove(); a.tr.remove(); renumber(); syncState();
            }},
            { label: 'Исключить из устройства', onclick: () => {
              if (b.p.target === 'device_paths') {
                // deselect path inside parent device
                let short = (a.p.code.indexOf(b.p.code + '.') === 0) ? a.p.code.substring(b.p.code.length + 1) : a.p.code;
                let newPaths = (b.p.paths || []).filter(pp => pp.path !== short && pp.path !== a.p.code);
                // mutate via refresh — easiest is to rewrite the row via makeRow
                let nextSub = b.tr.nextSibling;
                let newRow = {...b.p, paths: newPaths};
                let frag = document.createDocumentFragment();
                b.tr.parentNode.insertBefore(frag, b.tr);
                let placeholder = document.createComment('');
                b.tr.parentNode.insertBefore(placeholder, b.tr);
                b.tr.remove(); if (nextSub && nextSub.classList && nextSub.classList.contains('pub-sub')) nextSub.remove();
                let built = makeRow(newRow);
                placeholder.parentNode.insertBefore(built, placeholder);
                // makeRow also appended the sub-tr right after
                placeholder.remove();
                renumber(); syncState();
              } else {
                // device → convert to device_paths with all children except this one
                let dev = deviceMap[b.p.code];
                if (!dev) return;
                let shortExclude = (a.p.code.indexOf(b.p.code + '.') === 0) ? a.p.code.substring(b.p.code.length + 1) : a.p.code;
                let paths = dev.children
                  .map(c => ({ path: (c.code.indexOf(b.p.code + '.') === 0 ? c.code.substring(b.p.code.length + 1) : c.code),
                               component: inferComponent(c) }))
                  .filter(pp => pp.path !== shortExclude);
                let newRow = {...b.p, target: 'device_paths', paths};
                let nextSub = b.tr.nextSibling;
                let placeholder = document.createComment('');
                b.tr.parentNode.insertBefore(placeholder, b.tr);
                b.tr.remove(); if (nextSub && nextSub.classList && nextSub.classList.contains('pub-sub')) nextSub.remove();
                let built = makeRow(newRow);
                placeholder.parentNode.insertBefore(built, placeholder);
                placeholder.remove();
                renumber(); syncState();
              }
            }},
            { label: 'Показать устройство', onclick: () => b.tr._focus() }
          ]
        });
      }
    }

    // 3) device + device_paths of the same code
    for (let i = 0; i < rows.length; i++) {
      let a = rows[i];
      if (a.p.target !== 'device') continue;
      for (let j = 0; j < rows.length; j++) {
        if (i === j) continue;
        let b = rows[j];
        if (b.p.target !== 'device_paths' || b.p.code !== a.p.code) continue;
        conflicts.push({
          text: 'Устройство «' + a.p.code + '» публикуется и целиком, и выборочно.',
          actions: [
            { label: 'Оставить целиком, убрать выборку', onclick: () => {
              b.tr.nextSibling?.remove(); b.tr.remove(); renumber(); syncState();
            }},
            { label: 'Оставить выборку, убрать целиком', onclick: () => {
              a.tr.nextSibling?.remove(); a.tr.remove(); renumber(); syncState();
            }}
          ]
        });
      }
    }

    return conflicts;
  }

  function renderConflicts() {
    let list = detectConflicts();
    if (!list.length) { conflictsPanel.style.display = 'none'; return; }
    conflictsPanel.style.display = '';
    conflictsWrap.innerHTML = '';
    for (let c of list) {
      let row = el('div', 'ha-conflict');
      row.appendChild(el('div', 'ha-conflict__text', c.text));
      let actionsWrap = el('div', 'ha-conflict__actions');
      for (let a of c.actions) actionsWrap.appendChild(makeButton(a.label, 'ha-conflict__btn', a.onclick));
      row.appendChild(actionsWrap);
      conflictsWrap.appendChild(row);
    }
  }

  function refreshTreeBadges() {
    for (let node of valuesWrap.querySelectorAll('.ha-tree__node[data-code]')) {
      let code = node.getAttribute('data-code');
      let badge = node.querySelector(':scope > .ha-tree__head > .ha-tree__badge');
      let cov = coverageFor(code);
      let head = node.querySelector(':scope > .ha-tree__head');
      let addBtn = head.querySelector('.ha-tree__add');
      // Primary coverage label
      let label = '', cls = '';
      if (cov.find(c => c.kind === 'direct')) { label = '✓ опубликовано'; cls = 'is-direct'; }
      else if (cov.find(c => c.kind === 'device')) { label = '📦 через устройство'; cls = 'is-device'; }
      else if (cov.find(c => c.kind === 'device_paths_selected')) { label = '✓ в выборке'; cls = 'is-selected'; }
      else if (cov.find(c => c.kind === 'device_paths_unselected')) { label = '○ в устройстве, не выбран'; cls = 'is-unselected'; }
      if (!badge) {
        badge = el('span', 'ha-tree__badge');
        head.insertBefore(badge, addBtn);
      }
      badge.className = 'ha-tree__badge ' + cls;
      badge.innerText = label;
      badge.style.display = label ? '' : 'none';
      // Disable the + button if already covered as direct or device-wide
      if (addBtn) {
        let blocked = cov.find(c => c.kind === 'direct' || c.kind === 'device');
        addBtn.disabled = !!blocked;
        addBtn.style.opacity = blocked ? '0.4' : '';
        addBtn.title = blocked ? 'Уже в публикациях' : 'Добавить в публикации';
      }
    }
  }

  function renderValuesBrowser() {
    valuesWrap.classList.remove('loading');
    valuesWrap.innerHTML = '';
    // top-level: iterate flatValues but devices expose children; children of a device shown nested under it only
    let topLevel = [];
    let seenChildCodes = {};
    for (let v of flatValues) {
      if (v.isDevice) {
        topLevel.push(v);
        for (let c of v.children) seenChildCodes[c.code] = true;
      }
    }
    for (let v of flatValues) {
      if (!v.isDevice && !seenChildCodes[v.code]) topLevel.push(v);
    }
    if (!topLevel.length) {
      valuesWrap.appendChild(el('div', 'ha-empty', 'Устройство не вернуло значений.'));
      return;
    }
    for (let v of topLevel) valuesWrap.appendChild(renderTreeNode(v));
  }

  function renderTreeNode(v, isChild) {
    let node = el('div', 'ha-tree__node' + (isChild ? ' is-child' : ''));
    node.setAttribute('data-code', v.code);
    let head = el('div', 'ha-tree__head' + (v.isDevice ? ' is-device' : ''));
    node.appendChild(head);

    let toggle = el('span', 'ha-tree__toggle');
    toggle.innerText = v.isDevice ? '▸' : '·';
    head.appendChild(toggle);

    let title = el('span', 'ha-tree__title', (v.isDevice ? '📦 ' : '') + (v.title || v.code));
    head.appendChild(title);

    head.appendChild(el('span', 'ha-tree__code ha-code', v.code));
    head.appendChild(el('span', 'ha-tree__type', v.isDevice ? 'устройство' : (v.type || '—')));
    head.appendChild(el('span', 'ha-tree__val', v.isDevice
      ? (v.children.length + ' путей')
      : (v.val === '' || v.val == null ? '—' : String(v.val))));

    let addBtn = makeButton('＋', 'ha-tree__add', (e) => { e.stopPropagation(); addRowFromValue(v); });
    head.appendChild(addBtn);

    if (v.isDevice && v.children.length) {
      let kids = el('div', 'ha-tree__kids');
      kids.style.display = 'none';
      for (let c of v.children) kids.appendChild(renderTreeNode(c, true));
      node.appendChild(kids);
      let open = false;
      head.style.cursor = 'pointer';
      head.onclick = (e) => {
        if (e.target.closest('.ha-tree__add')) return;
        open = !open;
        kids.style.display = open ? '' : 'none';
        toggle.innerText = open ? '▾' : '▸';
      };
    }
    return node;
  }

  function addRowFromValue(v) {
    let pub = v.isDevice
      ? { target: 'device', code: v.code, name: v.title, component: 'sensor', group: 'separate', enabled: true, paths: [] }
      : { target: 'path',   code: v.code, name: v.title, component: inferComponent(v), group: 'separate', enabled: true, paths: [] };
    let existing = findPublicationRow(pub.target, pub.code);
    if (existing) {
      existing._focus();
      showPubHint('Такая публикация уже есть: ' + pub.code);
      return;
    }
    let rows = Array.from(tbody.querySelectorAll('tr.pub-row'));
    let last = rows[rows.length - 1];
    let lastSub = last ? last.nextSibling : null;
    if (last && last._isBlank()) {
      last.remove();
      if (lastSub && lastSub.className === 'pub-sub') lastSub.remove();
    }
    makeRow(pub);
    makeRow();
    renumber();
    syncState();
  }

  // ---- Backend ----
  function applyResponse(resp) {
    settings.classList.remove('loading');
    message.className = 'ha-message ' + (resp.err ? 'is-error' : 'is-ok');
    message.innerText = resp.err || resp.msg || '';
    if (!resp.err) {
      state = Object.assign(state, resp);
      enabledSel.value = state.enabled ? '1' : '0';
      prefixInp.value = state.prefix || 'homeassistant';
      state.publications = state.publications || [];
      renderPublications();
      updatePills();
    }
  }
  function sendCommand(extra) {
    settings.classList.add('loading');
    message.innerText = '';
    requestJson(url, extra || {}, 'POST', applyResponse, () => {
      settings.classList.remove('loading');
      message.className = 'ha-message is-error';
      message.innerText = 'Устройство не ответило.';
    });
  }
  function savePublications() {
    let pubs = readPublications();
    let rows = Array.from(tbody.querySelectorAll('tr.pub-row')).filter(tr => !tr._isBlank());
    let invalid = rows.find(tr => {
      let pub = tr._read();
      return pub.group === 'custom' && !pub.group_name;
    });
    if (invalid) {
      message.className = 'ha-message is-error';
      message.innerText = 'Укажите имя общего устройства HA.';
      invalid._focus();
      return;
    }
    state.publications = pubs;
    sendCommand({
      save_settings: 1,
      enabled: enabledSel.value,
      prefix: prefixInp.value,
      publications: JSON.stringify(pubs)
    });
  }

  renderPublications();
  updatePills();

  requestJson('/values', '', 'GET', (resp) => {
    flatValues = flattenValues(Array.isArray(resp) ? resp : []);
    deviceMap = {}; pathMap = {};
    for (let v of flatValues) {
      if (v.isDevice) deviceMap[v.code] = v;
      else pathMap[v.code] = v;
    }
    rebuildDatalists();
    renderValuesBrowser();
    // refresh existing rows previews without rebuilding the DOM so user edits survive
    for (let tr of tbody.querySelectorAll('tr.pub-row')) tr._refresh && tr._refresh();
    refreshTreeBadges();
    renderConflicts();
  }, () => {
    valuesWrap.classList.remove('loading');
    valuesWrap.innerHTML = '';
    valuesWrap.appendChild(el('div', 'ha-inline-note', 'Не удалось загрузить /values.'));
  });

  return wrapper;
}
