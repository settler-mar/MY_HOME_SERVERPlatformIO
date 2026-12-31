/* Offline Modbus RTU model. The simulated bus never opens a serial port. */
(function (root, factory) {
  const api = factory();
  if (typeof module === 'object' && module.exports) module.exports = api;
  else root.ModbusPrototype = api;
}(typeof window === 'object' ? window : this, function () {
  'use strict';

  const LIMITS = Object.freeze({templates: 6, parameters: 48, templateBytes: 16384, devices: 24, scanRegisters: 128});
  const BAUDRATES = [1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200];
  const READ_FC = [1, 2, 3, 4];
  const WRITE_FC = [5, 6, 16];
  const TYPES = ['BOOL', 'U16', 'S16', 'U32', 'S32', 'FLOAT32'];
  const ORDERS = ['ABCD', 'BADC', 'CDAB', 'DCBA'];
  const SAMPLE_DEVICES = Object.freeze([
    Object.freeze({address: 1, name: 'Demo power meter', baudrate: 9600, parity: 'N', stopBits: 1}),
    Object.freeze({address: 2, name: 'Demo relay', baudrate: 9600, parity: 'N', stopBits: 1}),
    Object.freeze({address: 5, name: 'Demo sensor', baudrate: 19200, parity: 'E', stopBits: 1})
  ]);

  function requireValue(condition, message) {
    if (!condition) throw new Error(message);
  }

  function integer(value, min, max) {
    return Number.isInteger(value) && value >= min && value <= max;
  }

  function idValid(id) {
    return typeof id === 'string' && /^[A-Za-z0-9][A-Za-z0-9_.-]{0,63}$/.test(id);
  }

  function nameValid(name) {
    return typeof name === 'string' && name.trim().length > 0 && name.length <= 128;
  }

  function parityCode(parity) {
    return {none: 'N', even: 'E', odd: 'O', N: 'N', E: 'E', O: 'O'}[parity];
  }

  function validateSerial(settings) {
    requireValue(settings && BAUDRATES.includes(settings.baudrate), 'Unsupported baud rate');
    requireValue(['N', 'E', 'O'].includes(parityCode(settings.parity)), 'Unsupported parity');
    requireValue([1, 2].includes(settings.stopBits), 'Stop bits must be 1 or 2');
  }

  function wordCount(parameter) {
    return ['U32', 'S32', 'FLOAT32'].includes(parameter.type) ? 2 : 1;
  }

  function validateRegister(register, words) {
    requireValue(integer(register, 0, 65536 - words), 'Register range exceeds 0–65535');
  }

  function validateParameter(parameter) {
    requireValue(parameter && idValid(parameter.id) && nameValid(parameter.name), 'Invalid parameter ID or name');
    requireValue(typeof parameter.unit === 'string' && parameter.unit.length <= 32, 'Invalid unit');
    requireValue(['R', 'RW', 'W', 'OFF'].includes(parameter.access), 'Invalid access mode');
    requireValue(TYPES.includes(parameter.type), 'Unsupported data type');
    requireValue(ORDERS.includes(parameter.order), 'Unsupported byte order');
    requireValue(Number.isFinite(parameter.scale) && parameter.scale !== 0, 'Scale must be finite and nonzero');
    requireValue(Number.isFinite(parameter.offset), 'Offset must be finite');
    requireValue(Number.isFinite(parameter.min) && Number.isFinite(parameter.max) && parameter.min <= parameter.max, 'Invalid value limits');
    if (parameter.type === 'BOOL') {
      requireValue(parameter.scale === 1 && parameter.offset === 0, 'BOOL requires scale 1 and offset 0');
    }
    const words = wordCount(parameter);
    if (parameter.access === 'R' || parameter.access === 'RW') {
      requireValue(READ_FC.includes(parameter.readFc), 'Invalid read function (FC01–04)');
      requireValue(parameter.readFc > 2 || parameter.type === 'BOOL', 'FC01/02 require BOOL');
      validateRegister(parameter.readReg, words);
    }
    if (parameter.access === 'W' || parameter.access === 'RW') {
      requireValue(WRITE_FC.includes(parameter.writeFc), 'Invalid write function (FC05/06/16)');
      requireValue(parameter.writeFc !== 5 || parameter.type === 'BOOL', 'FC05 requires BOOL');
      requireValue(parameter.writeFc !== 6 || words === 1, 'FC06 requires one register');
      validateRegister(parameter.writeReg, words);
    }
    return parameter;
  }

  function jsonBytes(json) {
    return encodeURIComponent(json).replace(/%[0-9A-F]{2}/gi, 'x').length;
  }

  function validateTemplate(template) {
    requireValue(template && idValid(template.id) && nameValid(template.name), 'Invalid template ID or name');
    requireValue(template.version === 1, 'Unsupported template version');
    validateSerial(template);
    requireValue(Array.isArray(template.parameters) && template.parameters.length <= LIMITS.parameters, 'Maximum 48 parameters');
    const ids = new Set();
    for (let i = 0; i < template.parameters.length; i++) {
      requireValue(Object.prototype.hasOwnProperty.call(template.parameters, i), 'Missing parameter');
      const parameter = template.parameters[i];
      validateParameter(parameter);
      requireValue(!ids.has(parameter.id), 'Duplicate parameter ID: ' + parameter.id);
      ids.add(parameter.id);
    }
    requireValue(jsonBytes(JSON.stringify(template)) <= LIMITS.templateBytes, 'Template exceeds 16 KiB');
    return template;
  }

  function importTemplate(json) {
    requireValue(typeof json === 'string' && jsonBytes(json) <= LIMITS.templateBytes, 'Template exceeds 16 KiB');
    return validateTemplate(JSON.parse(json));
  }

  function exportTemplate(template) {
    validateTemplate(template);
    const compact = JSON.stringify(template);
    const formatted = JSON.stringify(template, null, 2);
    return jsonBytes(formatted) <= LIMITS.templateBytes ? formatted : compact;
  }

  function parameter(id, name, options) {
    return Object.assign({id, name, unit: '', access: 'R', readFc: 3, readReg: 0, writeFc: 6,
      writeReg: 0, type: 'U16', order: 'ABCD', scale: 1, offset: 0, min: 0, max: 65535}, options);
  }

  function createState() {
    const meter = {id: 'demo-meter', name: 'Demo power meter', version: 1, baudrate: 9600, parity: 'N', stopBits: 1,
      parameters: [
        parameter('voltage', 'Voltage', {unit: 'V', scale: 0.1, max: 6553.5}),
        parameter('power', 'Active power', {unit: 'W', readReg: 1, type: 'U32', scale: 0.1, max: 429496729.5}),
        parameter('energy', 'Energy', {unit: 'kWh', readReg: 3, type: 'FLOAT32', order: 'CDAB', max: 1000000}),
        parameter('power_limit', 'Power limit', {unit: 'W', access: 'RW', readReg: 8, writeReg: 8, min: 100, max: 5000}),
        parameter('energy_limit', 'Energy limit', {unit: 'kWh', access: 'RW', readReg: 10, writeReg: 10, writeFc: 16, type: 'U32', order: 'CDAB', max: 1000000})
      ]};
    const relay = {id: 'demo-relay', name: 'Demo relay', version: 1, baudrate: 9600, parity: 'N', stopBits: 1,
      parameters: [
        parameter('relay_1', 'Relay 1', {access: 'RW', type: 'BOOL', readFc: 1, writeFc: 5, max: 1}),
        parameter('relay_2', 'Relay 2', {access: 'RW', type: 'BOOL', readFc: 1, readReg: 1, writeFc: 5, writeReg: 1, max: 1}),
        parameter('input_1', 'Digital input 1', {type: 'BOOL', readFc: 2, max: 1})
      ]};
    const sensor = {id: 'demo-sensor', name: 'Demo sensor', version: 1, baudrate: 19200, parity: 'E', stopBits: 1,
      parameters: [
        parameter('temperature', 'Temperature', {unit: '°C', readFc: 4, type: 'S16', scale: 0.1, min: -100, max: 100}),
        parameter('humidity', 'Humidity', {unit: '%', readFc: 4, readReg: 1, scale: 0.1, max: 100})
      ]};
    const templates = [meter, relay, sensor];
    const devices = SAMPLE_DEVICES.map((sample, index) => Object.assign({}, sample, {
      templateId: templates[index].id, pollMs: 1000, timeoutMs: 200, pauseMs: 20, retries: 1, writeEnabled: false
    }));
    return {templates, devices};
  }

  // Only these registers exist. Reading an absent register returns an exception.
  const registers = {
    1: {1: {}, 2: {}, 3: {0: 2304, 1: 0, 2: 15432, 3: 0xE666, 4: 0x42F6, 8: 2000, 10: 1000, 11: 0}, 4: {}},
    2: {1: {0: 0, 1: 1}, 2: {0: 1}, 3: {}, 4: {}},
    5: {1: {}, 2: {}, 3: {}, 4: {0: 0xffd6, 1: 527}}
  };
  // Writable simulated targets are separate from the user-defined access mode.
  const writable = {1: {3: [8, 10, 11]}, 2: {1: [0, 1]}, 5: {}};

  function validateAddress(address) {
    requireValue(integer(address, 1, 247), 'Slave address must be 1–247');
  }

  function findDevice(settings) {
    return SAMPLE_DEVICES.find(sample => sample.address === settings.address &&
      sample.baudrate === settings.baudrate && sample.parity === parityCode(settings.parity) &&
      sample.stopBits === settings.stopBits);
  }

  function readWords(settings, fc, start, count) {
    const sample = findDevice(settings);
    if (!sample) return {status: 'timeout'};
    const area = registers[sample.address][fc];
    const words = [];
    for (let i = 0; i < count; i++) {
      const word = area[start + i];
      if (word === undefined) return {status: 'exception'};
      words.push(word);
    }
    return {status: 'response', words};
  }

  function scanDevices(settings) {
    validateSerial(settings);
    validateAddress(settings.start);
    validateAddress(settings.end);
    requireValue(settings.start <= settings.end, 'Start address exceeds end address');
    const results = [];
    for (let address = settings.start; address <= settings.end; address++) {
      const target = Object.assign({}, settings, {address});
      const sample = findDevice(target);
      // Probe FC03, register zero. A valid exception response also proves presence.
      const result = readWords(target, 3, 0, 1);
      results.push({address, status: result.status, name: sample ? sample.name : '',
        baudrate: settings.baudrate, parity: settings.parity, stopBits: settings.stopBits});
    }
    return results;
  }

  function scanRegisters(settings) {
    validateSerial(settings);
    validateAddress(settings.address);
    requireValue(READ_FC.includes(settings.fc), 'Invalid read function (FC01–04)');
    validateRegister(settings.start, 1);
    validateRegister(settings.end, 1);
    requireValue(settings.start <= settings.end, 'Start register exceeds end register');
    requireValue(settings.end - settings.start + 1 <= LIMITS.scanRegisters, 'Maximum 128 registers per scan');
    const results = [];
    for (let register = settings.start; register <= settings.end; register++) {
      const result = readWords(settings, settings.fc, register, 1);
      results.push({address: settings.address, register, status: result.status,
        raw: result.words ? result.words[0] : null});
    }
    return results;
  }

  // The four documented byte orders are self-inverse permutations.
  function reorderBytes(bytes, order) {
    const indices = {ABCD: [0, 1, 2, 3], BADC: [1, 0, 3, 2], CDAB: [2, 3, 0, 1], DCBA: [3, 2, 1, 0]}[order];
    return indices.map(index => bytes[index]);
  }

  function validateCodecParameter(parameter) {
    requireValue(parameter && TYPES.includes(parameter.type), 'Unsupported data type');
    if (wordCount(parameter) === 2 || parameter.order !== undefined) {
      requireValue(ORDERS.includes(parameter.order), 'Unsupported byte order');
    }
  }

  function validateWords(words, count) {
    requireValue(Array.isArray(words) && words.length === count, 'Invalid word count');
    for (let i = 0; i < count; i++) {
      requireValue(Object.prototype.hasOwnProperty.call(words, i) && integer(words[i], 0, 65535), 'Invalid word');
    }
  }

  function decodeWords(words, parameter) {
    validateCodecParameter(parameter);
    validateWords(words, wordCount(parameter));
    if (parameter.type === 'BOOL') {
      requireValue(words[0] === 0 || words[0] === 1, 'BOOL register must be 0 or 1');
      return words[0];
    }
    if (parameter.type === 'U16') return words[0];
    if (parameter.type === 'S16') return words[0] < 32768 ? words[0] : words[0] - 65536;
    const bytes = reorderBytes([words[0] >> 8, words[0] & 255, words[1] >> 8, words[1] & 255], parameter.order);
    const view = new DataView(Uint8Array.from(bytes).buffer);
    if (parameter.type === 'U32') return view.getUint32(0);
    if (parameter.type === 'S32') return view.getInt32(0);
    return view.getFloat32(0);
  }

  function encodeWords(raw, parameter) {
    validateCodecParameter(parameter);
    requireValue(Number.isFinite(raw), 'Raw value must be finite');
    if (parameter.type === 'BOOL') {
      requireValue(raw === 0 || raw === 1, 'BOOL value must be 0 or 1');
      return [raw];
    }
    if (parameter.type !== 'FLOAT32') {
      const rounded = Math.round(raw);
      requireValue(Math.abs(raw - rounded) <= 1e-6, 'Value cannot be represented without loss');
      raw = rounded;
    }
    if (parameter.type === 'U16' || parameter.type === 'S16') {
      const limits = parameter.type === 'U16' ? [0, 65535] : [-32768, 32767];
      requireValue(integer(raw, limits[0], limits[1]), 'Raw value exceeds 16-bit range');
      return [raw & 65535];
    }
    const view = new DataView(new ArrayBuffer(4));
    if (parameter.type === 'U32') {
      requireValue(integer(raw, 0, 4294967295), 'Raw value exceeds uint32 range');
      view.setUint32(0, raw);
    } else if (parameter.type === 'S32') {
      requireValue(integer(raw, -2147483648, 2147483647), 'Raw value exceeds int32 range');
      view.setInt32(0, raw);
    } else {
      view.setFloat32(0, raw);
      requireValue(Number.isFinite(view.getFloat32(0)), 'Raw value exceeds float32 range');
    }
    const bytes = reorderBytes(new Uint8Array(view.buffer), parameter.order);
    return [(bytes[0] << 8) | bytes[1], (bytes[2] << 8) | bytes[3]];
  }

  function failure(status, message) {
    return {status, raw: null, value: null, message: message || ''};
  }

  function readParameter(device, parameter) {
    try {
      validateSerial(device);
      validateAddress(device.address);
      validateParameter(parameter);
      if (!['R', 'RW'].includes(parameter.access)) return failure('disabled', 'Read disabled');
      const result = readWords(device, parameter.readFc, parameter.readReg, wordCount(parameter));
      if (result.status !== 'response') return failure(result.status);
      const raw = decodeWords(result.words, parameter);
      const value = raw * parameter.scale + parameter.offset;
      requireValue(Number.isFinite(value), 'Decoded value is not finite');
      return {status: 'response', raw, value};
    } catch (error) {
      return failure('invalid', error.message);
    }
  }

  function writeParameter(device, parameter, value) {
    try {
      validateSerial(device);
      validateAddress(device.address);
      validateParameter(parameter);
      if (!['W', 'RW'].includes(parameter.access) || device.writeEnabled !== true) return failure('disabled', 'Write disabled');
      requireValue(Number.isFinite(value) && value >= parameter.min && value <= parameter.max, 'Value exceeds configured range');
      const words = encodeWords((value - parameter.offset) / parameter.scale, parameter);
      const raw = decodeWords(words, parameter);
      const encodedValue = raw * parameter.scale + parameter.offset;
      requireValue(Number.isFinite(encodedValue) && Math.abs(encodedValue - value) <= Math.max(1e-7, Math.abs(value) * 1e-7), 'Value cannot be represented without loss');
      requireValue(encodedValue >= parameter.min && encodedValue <= parameter.max, 'Encoded value exceeds configured range');
      const sample = findDevice(device);
      if (!sample) return failure('timeout', 'Write result is unknown');
      const fc = parameter.writeFc === 5 ? 1 : 3;
      const allowed = writable[sample.address][fc] || [];
      // Validate every target before writing any register.
      if (!words.every((word, i) => allowed.includes(parameter.writeReg + i))) return failure('exception');
      const area = registers[sample.address][fc];
      words.forEach((word, i) => { area[parameter.writeReg + i] = word; });
      return {status: 'response', raw, value: encodedValue};
    } catch (error) {
      return failure('invalid', error.message);
    }
  }

  function crc16(bytes) {
    let crc = 0xffff;
    for (const byte of bytes) {
      requireValue(integer(byte, 0, 255), 'Invalid frame byte');
      crc ^= byte;
      for (let bit = 0; bit < 8; bit++) crc = (crc & 1) ? (crc >>> 1) ^ 0xa001 : crc >>> 1;
    }
    return crc;
  }

  function appendCrc(frame) {
    const crc = crc16(frame);
    frame.push(crc & 255, crc >> 8);
    return frame;
  }

  function buildReadFrame(address, fc, start, count) {
    validateAddress(address);
    requireValue(READ_FC.includes(fc), 'Invalid read function (FC01–04)');
    requireValue(integer(count, 1, fc <= 2 ? 2000 : 125), 'Invalid read count');
    validateRegister(start, count);
    const frame = [address, fc, start >> 8, start & 255, count >> 8, count & 255];
    return appendCrc(frame);
  }

  function buildWriteFrame(address, fc, start, values) {
    validateAddress(address);
    requireValue(WRITE_FC.includes(fc), 'Invalid write function (FC05/06/16)');
    requireValue(Array.isArray(values) && values.length >= 1 && values.length <= (fc === 16 ? 123 : 1), 'Invalid write count');
    validateRegister(start, values.length);
    validateWords(values, values.length);
    const frame = [address, fc, start >> 8, start & 255];
    if (fc === 5) {
      requireValue([0, 1].includes(values[0]), 'FC05 requires 0 or 1');
      frame.push(values[0] ? 255 : 0, 0);
    } else if (fc === 6) frame.push(values[0] >> 8, values[0] & 255);
    else {
      frame.push(0, values.length, values.length * 2);
      values.forEach(value => frame.push(value >> 8, value & 255));
    }
    return appendCrc(frame);
  }

  return {LIMITS, BAUDRATES, SAMPLE_DEVICES, createState, validateTemplate, scanDevices, scanRegisters,
    readParameter, writeParameter, exportTemplate, importTemplate, decodeWords, encodeWords, crc16, buildReadFrame, buildWriteFrame};
}));
