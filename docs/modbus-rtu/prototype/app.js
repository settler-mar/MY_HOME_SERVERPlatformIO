'use strict';

(function () {
  const M = window.ModbusPrototype;
  const $ = id => document.getElementById(id);
  const storageKey = 'my-home-modbus-prototype-v1';
  const baudChoices = [1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200];
  const parityChoices = [['N', 'None'], ['E', 'Even'], ['O', 'Odd']];
  const normalizeParity = value => ({none:'N',even:'E',odd:'O'}[value] || value);
  const copy = value => JSON.parse(JSON.stringify(value));
  let idSequence = 0;
  const newId = prefix => prefix + '_' + Date.now().toString(36) + '_' + (++idSequence).toString(36);
  let state, draft, editingAddress = null, dirty = false, selectedTemplate = '';
  let logs = [], counters = {}, testValues = new Map();
  let noticeTimer, rejectedStorage = null;
  function showNotice(message, error) {
    const node = $('notice');
    node.textContent = message;
    node.hidden = false;
    node.className = error ? 'error' : '';
    clearTimeout(noticeTimer);
    if (!error) noticeTimer = setTimeout(() => { node.hidden = true; }, 5500);
  }
  function attempt(action) {
    try { action(); } catch (error) { showNotice(error.message || String(error), true); }
  }
  function tab(name) {
    document.querySelectorAll('[data-tab]').forEach(el => el.classList.toggle('active', el.dataset.tab === name));
    document.querySelectorAll('.page').forEach(el => { el.hidden = el.id !== name; });
  }
  function make(tag, value, className) {
    const node = document.createElement(tag);
    if (value !== undefined && value !== null) node.textContent = String(value);
    if (className) node.className = className;
    return node;
  }
  function button(label, action, className) {
    const node = make('button', label, className);
    node.type = 'button';
    node.onclick = () => attempt(action);
    return node;
  }
  function empty(tbody, count, message) {
    const td = make('td', message, 'hint');
    td.colSpan = count;
    const tr = make('tr');
    tr.append(td);
    tbody.replaceChildren(tr);
  }
  function row(parent, ...cells) {
    const tr = make('tr');
    cells.forEach(value => {
      const td = make('td');
      if (value instanceof Node) td.append(value);
      else td.textContent = value === null || value === undefined ? '—' : String(value);
      tr.append(td);
    });
    parent.append(tr);
    return tr;
  }
  function status(value) {
    return make('span', value, 'tag ' + (['response','exception','timeout','invalid'].includes(value) ? value : ''));
  }
  function options(select, choices, value) {
    select.replaceChildren();
    choices.forEach(choice => {
      const pair = Array.isArray(choice) ? choice : [choice, choice];
      const option = make('option', pair[1]);
      option.value = String(pair[0]);
      select.append(option);
    });
    if (value !== undefined && value !== null) select.value = String(value);
  }
  function int(value, min, max, label) {
    const s = String(value).trim();
    if (!/^(?:[0-9]+|0x[0-9a-f]+)$/i.test(s)) throw Error(label + ': enter a decimal or hexadecimal integer.');
    const n = Number(s);
    if (!Number.isInteger(n) || n < min || n > max) throw Error(label + ': range ' + min + '–' + max + '.');
    return n;
  }
  function number(value, label) {
    if (String(value).trim() === '' || !Number.isFinite(Number(value))) throw Error(label + ': enter a finite number.');
    return Number(value);
  }
  function hex(value) {
    if (value === null || value === undefined) return '—';
    if (Array.isArray(value)) return value.map(hex).join(' ');
    return '0x' + Number(value).toString(16).toUpperCase().padStart(4, '0');
  }
  function display(value) {
    if (value === null || value === undefined) return '—';
    if (typeof value === 'number' && !Number.isInteger(value)) return String(Number(value.toPrecision(8)));
    if (Array.isArray(value)) return value.join(', ');
    return String(value);
  }
  function uart(d) { return d.baudrate + ' / 8' + d.parity + d.stopBits; }
  function templateById(id) { return state.templates.find(t => t.id === id); }
  function record(operation, address, result, details) {
    counters[result] = (counters[result] || 0) + 1;
    logs.push({time:new Date().toLocaleTimeString(), operation, address, result, details});
    if (logs.length > 200) logs.shift();
  }
  function renderDiagnostics() {
    const stats = $('diagnostic-stats');
    stats.replaceChildren();
    const total = Object.values(counters).reduce((sum, n) => sum + n, 0);
    [['Requests',total],['Responses',counters.response || 0],['Exceptions',counters.exception || 0],['Timeouts',counters.timeout || 0],['Rejected / disabled',(counters.invalid || 0) + (counters.disabled || 0)]].forEach(([label,n]) => {
      const box = make('div',null,'stat'); box.append(make('span',label),make('strong',n)); stats.append(box);
    });
    const body = $('diagnostic-log');
    body.replaceChildren();
    logs.slice().reverse().forEach(entry => row(body,entry.time,entry.operation,entry.address,status(entry.result),entry.details));
    if (!logs.length) empty(body,5,'No operations yet.');
  }
  function persist() {
    try {
      if (rejectedStorage !== null) {
        // Do not replace a configuration changed in another tab.
        if (localStorage.getItem(storageKey) !== rejectedStorage) return false;
        const backupKey = storageKey + '-backup-' + Date.now();
        let backedUp = false;
        try {
          localStorage.setItem(backupKey, rejectedStorage);
          backedUp = localStorage.getItem(backupKey) === rejectedStorage;
        } catch (_) { /* Keep the original unless the operator confirms replacement. */ }
        if (!backedUp && !window.confirm('The invalid saved configuration could not be backed up. Replace it?')) return false;
        if (localStorage.getItem(storageKey) !== rejectedStorage) return false;
      }
      localStorage.setItem(storageKey, JSON.stringify(state));
      rejectedStorage = null;
      return true;
    } catch (_) { return false; }
  }
  function announceSave(message) {
    showNotice(message + (persist() ? '' : ' Changes remain in this page only; saved configuration was not replaced.'));
  }
  function loadState() {
    let raw;
    try { raw = localStorage.getItem(storageKey); } catch (_) {
      showNotice('Local storage is unavailable. Configuration will not survive a reload.',true);
      return M.createState();
    }
    if (raw === null) return M.createState();
    try {
      const saved = JSON.parse(raw);
      if (!Array.isArray(saved.templates) || !Array.isArray(saved.devices) || saved.templates.length > 6 || saved.devices.length > 24) throw Error('Invalid state');
      const templateIds = new Set();
      saved.templates.forEach(t => {
        t.parity = normalizeParity(t.parity);
        M.validateTemplate(t);
        if (templateIds.has(t.id)) throw Error('Duplicate template');
        templateIds.add(t.id);
      });
      const addresses = new Set();
      saved.devices.forEach(d => {
        d.parity = normalizeParity(d.parity);
        validateDevice(d);
        if (!templateIds.has(d.templateId) || addresses.has(d.address)) throw Error('Invalid or duplicate device');
        addresses.add(d.address);
        // Do not restore a write authorization across a page reload.
        d.writeEnabled = false;
      });
      return saved;
    } catch (error) {
      rejectedStorage = raw;
      showNotice('Stored configuration is invalid. Demo configuration loaded; original preserved: ' + error.message,true);
      return M.createState();
    }
  }
  function validateDevice(d) {
    if (!Number.isInteger(d.address)) throw Error('Invalid address type.');
    int(d.address,1,247,'Address');
    if (typeof d.name !== 'string' || !d.name.trim()) throw Error('Device name is required.');
    if (!baudChoices.includes(d.baudrate) || !['N','E','O'].includes(d.parity) || ![1,2].includes(d.stopBits)) throw Error('Invalid UART.');
    if (![d.pollMs,d.timeoutMs,d.pauseMs,d.retries].every(Number.isInteger)) throw Error('Invalid timing settings.');
    int(d.pollMs,1,3600000,'Poll interval'); int(d.timeoutMs,1,60000,'Timeout');
    int(d.pauseMs,0,60000,'Pause'); int(d.retries,0,10,'Retries');
    if (typeof d.writeEnabled !== 'boolean') throw Error('Invalid write authorization.');
  }
  function scanOptions(form) {
    return {baudrate:Number(form.elements.baudrate.value),parity:form.elements.parity.value,stopBits:Number(form.elements.stopBits.value)};
  }
  function applyUart(form, source) {
    ['baudrate','parity','stopBits'].forEach(key => { form.elements[key].value = String(source[key]); });
  }
  function countResults(rows) {
    const count = key => rows.filter(item => item.status === key).length;
    return rows.length + ' requests · ' + count('response') + ' responses · ' + count('exception') + ' exceptions · ' + count('timeout') + ' timeouts';
  }
  function deviceScan() {
    const form = $('device-scan');
    const args = Object.assign(scanOptions(form), {start:int(form.elements.start.value,1,247,'First address'),end:int(form.elements.end.value,1,247,'Last address')});
    if (args.end < args.start) throw Error('The last address must be at least the first address.');
    const results = M.scanDevices(args);
    const body = $('device-results');
    body.replaceChildren();
    results.forEach(result => {
      record('Device scan',result.address,result.status,uart(result));
      const actions = make('div');
      if (result.status === 'response' || result.status === 'exception') {
        actions.append(button('Registers',() => {
          const f = $('register-scan'); f.elements.address.value = result.address; applyUart(f,result);
          f.scrollIntoView({block:'center', behavior:'smooth'});
        }));
        if (!state.devices.some(d => d.address === result.address)) actions.append(button('Add device',() => beginDevice(null,result)));
        else actions.append(button('Configured · Edit',() => beginDevice(result.address)));
      }
      row(body,result.address,status(result.status),result.name || '—',uart(result),actions);
    });
    $('device-summary').textContent = countResults(results) + ' · An exception also confirms a response; a timeout does not prove absence.';
    renderDiagnostics();
  }
  function registerScan() {
    const form = $('register-scan');
    const args = Object.assign(scanOptions(form), {address:int(form.elements.address.value,1,247,'Address'),fc:Number(form.elements.fc.value),start:int(form.elements.start.value,0,65535,'First offset'),end:int(form.elements.end.value,0,65535,'Last offset')});
    if (args.end < args.start || args.end - args.start + 1 > 128) throw Error('Select a range of 1–128 offsets.');
    const results = M.scanRegisters(args);
    const body = $('register-results'); body.replaceChildren();
    results.forEach(result => {
      record('Register scan',result.address,result.status,'FC ' + args.fc + ' · offset ' + result.register + ' · raw ' + display(result.raw));
      const action = result.status === 'response' ? button('Add parameter',() => {
        if (!draft) newTemplate();
        if (!draft) return;
        appendParam({readFc:args.fc,readReg:result.register,name:'Register ' + result.register,type:args.fc < 3 ? 'BOOL' : 'U16',writeFc:args.fc < 3 ? 5 : 6,writeReg:result.register});
        tab('templates');
      }) : '';
      row(body,result.register,hex(result.register),status(result.status),display(result.raw),hex(result.raw),action);
    });
    $('register-summary').textContent = countResults(results);
    renderDiagnostics();
  }
  function refreshTemplatePicker() {
    const choices = state.templates.map(t => [t.id,t.name]);
    if (draft && !templateById(draft.id)) choices.push([draft.id,draft.name + ' (draft)']);
    options($('template-select'),choices,draft ? draft.id : selectedTemplate);
    $('template-count').textContent = state.templates.length + ' / 6 saved templates';
  }
  function selectTemplate(id) {
    const item = templateById(id);
    selectedTemplate = item ? id : '';
    draft = item ? copy(item) : null;
    dirty = false;
    renderTemplate();
  }
  function canLeaveDraft() {
    return !dirty || window.confirm('Discard unsaved template changes?');
  }
  function updateTemplateStatus() {
    $('template-state').textContent = dirty ? 'Unsaved changes' : 'Saved';
    $('template-state').className = 'tag ' + (dirty ? 'exception' : 'response');
  }
  function touch() { dirty = true; updateTemplateStatus(); }
  function field(name, value, setter, choices, numeric) {
    const label = make('label',name);
    const input = make(choices ? 'select' : 'input');
    if (choices) options(input,choices,value);
    else { input.value = value === undefined || value === null ? '' : String(value); if (numeric) input.inputMode = 'decimal'; }
    input.addEventListener(choices ? 'change' : 'input',() => {
      setter(numeric ? input.value.trim() === '' ? '' : Number(input.value) : input.value);
      touch();
    });
    label.append(input);
    return label;
  }
  function renderTemplate() {
    refreshTemplatePicker();
    $('template-editor').hidden = !draft;
    ['copy-template','export-template','delete-template'].forEach(id => { $(id).disabled = !draft; });
    if (!draft) return;
    $('delete-template').disabled = !templateById(draft.id) || state.devices.some(d => d.templateId === draft.id);
    $('export-template').disabled = !templateById(draft.id);
    updateTemplateStatus();
    const fields = $('model-fields');
    fields.replaceChildren(field('Model name',draft.name,v => draft.name=v),
      field('Baud rate',draft.baudrate,v => draft.baudrate=v,baudChoices,true),
      field('Parity',draft.parity,v => draft.parity=v,parityChoices),
      field('Stop bits',draft.stopBits,v => draft.stopBits=v,[1,2],true));
    const dependencies = state.devices.filter(d => d.templateId === draft.id);
    $('model-dependencies').textContent = 'ID: ' + draft.id + ' · Schema version: ' + draft.version + ' · ' + dependencies.length + ' dependent devices' +
      (dependencies.length ? ' (' + dependencies.map(d => d.address + ': ' + d.name).join(', ') + ')' : '') +
      ' · ' + draft.parameters.length + '/48 parameters';
    const body = $('param-rows');
    body.replaceChildren();
    draft.parameters.forEach(p => {
      const f = (label,key,choices,numeric) => field(label,p[key],v => p[key]=v,choices,numeric);
      const group = (...nodes) => { const container = make('div'); container.append(...nodes); return container; };
      row(body,group(f('Name','name'),f('Unit','unit'),make('small',p.id,'hint')),
        f('Mode','access',['OFF','R','RW','W']),group(f('Function','readFc',[1,2,3,4],true),f('Offset','readReg',null,true)),
        group(f('Function','writeFc',[5,6,16],true),f('Offset','writeReg',null,true)),
        group(f('Type','type',['BOOL','U16','S16','U32','S32','FLOAT32']),f('Order','order',['ABCD','BADC','CDAB','DCBA'])),
        group(f('Scale','scale',null,true),f('Offset','offset',null,true)),
        group(f('Minimum','min',null,true),f('Maximum','max',null,true)),
        button('×',() => { draft.parameters = draft.parameters.filter(item => item.id !== p.id); touch(); renderTemplate(); },'danger'));
    });
    if (!draft.parameters.length) empty(body,8,'No parameters. Add a parameter here or from the scanner.');
  }
  function newTemplate() {
    if (!canLeaveDraft()) return;
    if (state.templates.length >= 6) throw Error('Template limit reached.');
    draft = {id:newId('model'),name:'New template',version:1,baudrate:9600,parity:'N',stopBits:1,parameters:[]};
    touch(); renderTemplate();
  }
  function appendParam(fields) {
    if (!draft) throw Error('Create a template first.');
    if (draft.parameters.length >= 48) throw Error('Parameter limit reached.');
    const p = Object.assign({id:newId('param'),name:'Parameter ' + (draft.parameters.length + 1),unit:'',access:'R',readFc:3,readReg:0,writeFc:6,writeReg:0,type:'U16',order:'ABCD',scale:1,offset:0,min:0,max:65535},fields || {});
    if (p.type === 'BOOL') p.max = 1;
    draft.parameters.push(p);
    touch(); renderTemplate();
  }
  function saveTemplate() {
    if (!draft) return;
    M.validateTemplate(draft);
    const previous = templateById(draft.id);
    if (previous && state.devices.some(d => d.templateId === draft.id) && !window.confirm('Apply this map to every device using it? Write permissions will be disabled.')) return;
    if (!previous && state.templates.length >= 6) throw Error('Template limit reached.');
    const updated = copy(draft);
    if (previous) {
      state.templates[state.templates.indexOf(previous)] = updated;
      state.devices.filter(d => d.templateId === draft.id).forEach(d => { d.writeEnabled = false; });
    } else state.templates.push(updated);
    testValues.clear();
    selectTemplate(updated.id); renderDevices();
    announceSave('Template validated and saved.');
  }
  function refreshDeviceTemplatePicker(id) {
    options($('device-form').elements.templateId,state.templates.map(t => [t.id,t.name]),id);
  }
  function beginDevice(address, scanResult) {
    if (!state.templates.length) throw Error('Create and save a template before adding a device.');
    const current = state.devices.find(d => d.address === address);
    if (!current && state.devices.length >= 24) throw Error('Device limit reached.');
    const chosen = scanResult ? state.templates.find(t => t.baudrate === scanResult.baudrate && t.parity === scanResult.parity && t.stopBits === scanResult.stopBits) : null;
    const t = current ? templateById(current.templateId) : (chosen || state.templates[0]);
    let firstFree = 1;
    while (state.devices.some(d => d.address === firstFree)) firstFree++;
    const d = current || {address:scanResult ? scanResult.address : firstFree,name:scanResult && scanResult.name ? scanResult.name : 'New device',templateId:t.id,baudrate:t.baudrate,parity:t.parity,stopBits:t.stopBits,pollMs:1000,timeoutMs:250,pauseMs:10,retries:1,writeEnabled:false};
    editingAddress = current ? current.address : null;
    refreshDeviceTemplatePicker(d.templateId);
    const form = $('device-form');
    Object.keys(d).forEach(key => {
      const input = form.elements[key];
      if (!input) return;
      if (key === 'writeEnabled') input.checked = d[key];
      else input.value = String(d[key]);
    });
    if (scanResult) applyUart(form,scanResult);
    $('device-editor').hidden = false; tab('devices');
  }
  function renderDevices() {
    const body = $('device-list'); body.replaceChildren();
    state.devices.forEach(d => {
      const t = templateById(d.templateId);
      const actions = make('div');
      actions.append(button('Edit',() => beginDevice(d.address)),
        button('Delete',() => {
          if (!window.confirm('Remove device ' + d.address + '?')) return;
          state.devices = state.devices.filter(item => item.address !== d.address);
          if (editingAddress === d.address) $('device-editor').hidden = true;
          testValues.clear(); renderDevices(); renderTemplate(); announceSave('Device removed.');
        },'danger'));
      row(body,d.address,d.name,t ? t.name : '—',uart(d),d.pollMs + ' ms',d.writeEnabled ? 'Enabled' : 'Disabled',actions);
    });
    if (!state.devices.length) empty(body,7,'No configured devices.');
    const old = $('test-device').value;
    options($('test-device'),state.devices.map(d => [d.address,d.address + ' · ' + d.name]));
    if (state.devices.some(d => String(d.address) === old)) $('test-device').value = old;
    renderTestRows();
  }
  function saveDevice() {
    const form = $('device-form'), f = form.elements;
    const d = Object.assign(scanOptions(form),{
      address:int(f.address.value,1,247,'Address'),name:f.name.value.trim(),templateId:f.templateId.value,
      pollMs:int(f.pollMs.value,1,3600000,'Poll interval'),timeoutMs:int(f.timeoutMs.value,1,60000,'Timeout'),
      pauseMs:int(f.pauseMs.value,0,60000,'Pause'),retries:int(f.retries.value,0,10,'Retries'),writeEnabled:f.writeEnabled.checked
    });
    validateDevice(d);
    if (!templateById(d.templateId)) throw Error('Select a saved template.');
    if (state.devices.some(item => item.address === d.address && item.address !== editingAddress)) throw Error('Address already in use.');
    const previous = state.devices.find(item => item.address === editingAddress);
    if (!previous && state.devices.length >= 24) throw Error('Device limit reached.');
    if (d.writeEnabled && !window.confirm('Enable simulated write commands for address ' + d.address + '?')) return;
    if (previous) state.devices[state.devices.indexOf(previous)] = d;
    else state.devices.push(d);
    testValues.clear();
    $('device-editor').hidden = true; renderDevices(); renderTemplate(); announceSave('Device saved.');
  }
  function testDevice() { return state.devices.find(d => String(d.address) === $('test-device').value); }
  function resultKey(d,p) { return d.address + ':' + d.templateId + ':' + p.id; }
  function testRead(d,p) {
    const result = M.readParameter(d,p);
    testValues.set(resultKey(d,p),result);
    record('Read',d.address,result.status,p.name + ' · raw ' + display(result.raw) + (result.message ? ' · ' + result.message : ''));
  }
  function testWrite(d,p,input) {
    if (!d.writeEnabled || !['RW','W'].includes(p.access)) throw Error('Write not authorized.');
    const value = number(input.value,'Write value');
    if (!window.confirm('Write ' + value + ' to simulated device ' + d.address + ', ' + p.name + '?')) return;
    const result = M.writeParameter(d,p,value);
    testValues.set(resultKey(d,p),result);
    record('Write',d.address,result.status,p.name + ' · value ' + value + (result.message ? ' · ' + result.message : ''));
    let message = result.status === 'response' ? 'Simulated write acknowledged.' : 'Write result: ' + result.status;
    if (result.status === 'response' && p.access === 'RW') {
      testRead(d,p);
      const readback = testValues.get(resultKey(d,p));
      message += ' Readback: ' + (readback.status === 'response' ? display(readback.value) : readback.status) + '.';
    }
    if (result.status === 'timeout') message += ' The write outcome is unknown.';
    renderTestRows(); renderDiagnostics();
    showNotice(message,result.status !== 'response');
  }
  function renderTestRows() {
    const body = $('test-rows'), d = testDevice(); body.replaceChildren();
    $('read-all').disabled = !d;
    const t = d && templateById(d.templateId);
    if (!t) { empty(body,6,'Select a configured device.'); return; }
    t.parameters.forEach(p => {
      const result = testValues.get(resultKey(d,p));
      const actions = make('div');
      if (['R','RW'].includes(p.access)) actions.append(button('Read',() => { testRead(d,p); renderTestRows(); renderDiagnostics(); }));
      if (['RW','W'].includes(p.access)) {
        const wrap = make('div',null,'test-write');
        const input = make('input'); input.placeholder = 'Value'; input.inputMode = 'decimal'; input.setAttribute('aria-label','Write value for ' + p.name);
        input.disabled = !d.writeEnabled;
        const write = button('Write',() => testWrite(d,p,input)); write.disabled = !d.writeEnabled;
        wrap.append(input,write); actions.append(wrap);
      }
      const regs = (['RW','R'].includes(p.access) ? 'R: ' + p.readFc + '/' + p.readReg : '') + (['RW','W'].includes(p.access) ? ' W: ' + p.writeFc + '/' + p.writeReg : '');
      row(body,p.name + (p.unit ? ' ('+p.unit+')' : ''),p.access,regs || '—',result ? display(result.value) : '—',status(result ? result.status : 'not read'),actions);
    });
    if (!t.parameters.length) empty(body,6,'This template has no parameters.');
  }
  if (!M) { showNotice('Simulator engine is unavailable.',true); return; }
  document.querySelectorAll('.baud').forEach(select => options(select,baudChoices,9600));
  document.querySelectorAll('.parity').forEach(select => options(select,parityChoices,'N'));
  document.querySelectorAll('.stopbits').forEach(select => options(select,[1,2],1));
  document.querySelectorAll('[data-tab]').forEach(el => el.onclick = () => tab(el.dataset.tab));
  state = loadState();
  $('device-scan').onsubmit = event => { event.preventDefault(); attempt(deviceScan); };
  $('register-scan').onsubmit = event => { event.preventDefault(); attempt(registerScan); };
  $('template-select').onchange = () => {
    const id = $('template-select').value;
    if (!canLeaveDraft()) { refreshTemplatePicker(); return; }
    selectTemplate(id);
  };
  $('new-template').onclick = () => attempt(newTemplate);
  $('copy-template').onclick = () => attempt(() => {
    if (!draft) return;
    if (state.templates.length >= 6) throw Error('Template limit reached.');
    draft = copy(draft); draft.id = newId('model'); draft.name += ' (copy)'; touch(); renderTemplate();
  });
  $('new-param').onclick = () => attempt(() => appendParam());
  $('discard-template').onclick = () => { if (canLeaveDraft()) selectTemplate(selectedTemplate || (state.templates[0] || {}).id); };
  $('save-template').onclick = () => attempt(saveTemplate);
  $('delete-template').onclick = () => attempt(() => {
    if (!draft || state.devices.some(d => d.templateId === draft.id)) throw Error('Template is in use.');
    if (!window.confirm('Delete the saved template?')) return;
    state.templates = state.templates.filter(t => t.id !== draft.id);
    selectTemplate((state.templates[0] || {}).id); renderDevices(); announceSave('Template deleted.');
  });
  $('import-template').onclick = () => { $('file-import').value = ''; $('file-import').click(); };
  $('file-import').onchange = async () => {
    try {
      const file = $('file-import').files[0]; if (!file) return;
      if (file.size > 16384) throw Error('File exceeds 16 KiB.');
      const imported = M.importTemplate(await file.text());
      imported.parity = normalizeParity(imported.parity);
      if (state.templates.length >= 6) throw Error('Template limit reached.');
      if (!canLeaveDraft()) return;
      if (templateById(imported.id)) {
        if (!window.confirm('A template with this ID exists. Import as a separate copy?')) return;
        imported.id = newId('model');
        imported.name = (imported.name.slice(0,115) + ' (imported)');
      }
      draft = imported; touch(); renderTemplate(); showNotice('Template imported as a draft. Validate & save to add it.');
    } catch(error) { showNotice(error.message,true); }
  };
  $('export-template').onclick = () => attempt(() => {
    if (!draft) return;
    const saved = templateById(draft.id);
    if (!saved || dirty) throw Error('Save changes before export.');
    const blob = new Blob([M.exportTemplate(saved)],{type:'application/json'});
    const url = URL.createObjectURL(blob);
    const link = make('a'); link.href = url; link.download = saved.id.replace(/[^a-zA-Z0-9_-]/g,'_') + '.json'; link.click();
    setTimeout(() => URL.revokeObjectURL(url),1000);
  });
  $('new-device').onclick = () => attempt(() => beginDevice(null));
  $('cancel-device').onclick = () => { $('device-editor').hidden = true; };
  $('device-form').onsubmit = event => { event.preventDefault(); attempt(saveDevice); };
  $('device-form').elements.templateId.onchange = () => {
    const t = templateById($('device-form').elements.templateId.value); if (t) applyUart($('device-form'),t);
    $('device-form').elements.writeEnabled.checked = false;
  };
  $('test-device').onchange = renderTestRows;
  $('read-all').onclick = () => attempt(() => {
    const d = testDevice(), t = d && templateById(d.templateId);
    if (!t) return;
    t.parameters.filter(p => ['R','RW'].includes(p.access)).forEach(p => testRead(d,p));
    renderTestRows(); renderDiagnostics();
  });
  $('clear-diagnostics').onclick = () => { logs=[]; counters={}; renderDiagnostics(); };
  selectTemplate((state.templates[0] || {}).id); renderDevices(); renderDiagnostics();
  empty($('device-results'),5,'No scan results.');
  empty($('register-results'),6,'No register results.');
})();
