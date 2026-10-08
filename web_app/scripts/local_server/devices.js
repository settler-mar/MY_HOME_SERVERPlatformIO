const fs = require('fs');
const path = require('path');

const DEVICES_PATH = path.join(__dirname, 'devices.json');

function load() {
  if (!fs.existsSync(DEVICES_PATH)) return [];
  try {
    return JSON.parse(fs.readFileSync(DEVICES_PATH, 'utf8'));
  } catch {
    return [];
  }
}

function save(list) {
  fs.writeFileSync(DEVICES_PATH, JSON.stringify(list, null, 2));
}

function upsert(dev) {
  const list = load();
  const i = list.findIndex((d) => d.ip === dev.ip);
  if (i >= 0) list[i] = { ...list[i], ...dev };
  else list.push(dev);
  save(list);
  return list;
}

function remove(ip) {
  const list = load().filter((d) => d.ip !== ip);
  save(list);
  return list;
}

module.exports = { load, save, upsert, remove, DEVICES_PATH };
