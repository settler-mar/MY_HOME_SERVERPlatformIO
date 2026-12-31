'use strict';
const ALARM = 'my-home-120-seconds';
const initial = {enabled:false, tabId:null, lastAttempt:null, checks:0, status:'OFF'};
let serial = Promise.resolve();
async function state() {
  const data = await chrome.storage.local.get('watchdog');
  return Object.assign({}, initial, data.watchdog || {});
}
async function save(s, label, reason) {
  s.status = label;
  s.lastCheck = new Date().toISOString();
  s.reason = reason;
  await chrome.storage.local.set({watchdog:s});
  await chrome.action.setBadgeText({text:label});
  await chrome.action.setBadgeBackgroundColor({color:label==='STOP'?'#b91c1c':label==='OFF'?'#6b7280':'#166534'});
  await chrome.action.setTitle({title:`MY_HOME Watchdog | ${label} | ${reason} | ${new Date().toLocaleTimeString()}`});
}
async function stop(s, reason, label='STOP') {
  s.enabled=false;
  await chrome.alarms.clear(ALARM);
  await save(s,label,reason);
}
async function check() {
  const s=await state();
  if (!s.enabled) return;
  s.checks++;
  let result;
  try { result=await chrome.tabs.sendMessage(s.tabId,{type:'CHECK',lastAttempt:s.lastAttempt}); }
  catch (_) { return stop(s,'Вкладка недоступна. Открой чат и запусти Watchdog снова.'); }
  if (!result || result.status==='STOP') return stop(s,result ? result.reason : 'Нет ответа вкладки');
  if (result.status==='BUSY' || result.status==='WAIT') return save(s,result.status,result.reason);
  if (result.status!=='READY' || !result.key || result.key===s.lastAttempt)
    return stop(s,'Неопределённое состояние. Отправка запрещена.');
  const previous=s.lastAttempt;
  // Persist before sending to prevent duplicate delivery after a service-worker restart.
  s.lastAttempt=result.key;
  await save(s,'TRY','Проверка перед отправкой');
  let sent;
  try { sent=await chrome.tabs.sendMessage(s.tabId,{type:'SEND',key:result.key}); }
  catch (_) { return stop(s,'Результат отправки неизвестен. Повтор запрещён.'); }
  if (sent && sent.status==='SENT') return save(s,'SENT',sent.reason);
  if (sent && sent.status==='NO_SEND') { s.lastAttempt=previous; return save(s,'WAIT',sent.reason); }
  return stop(s,sent ? sent.reason : 'Неизвестный результат отправки');
}
function enqueue(fn) {
  serial=serial.then(fn).catch(async () => {try {await stop(await state(),'Ошибка расширения. Повтор запрещён.');} catch (_) {}});
}
async function restore() {
  const s=await state();
  if (!s.enabled) { await chrome.alarms.clear(ALARM); return save(s,s.status,s.reason || 'Нажмите значок для запуска'); }
  if (!(await chrome.alarms.get(ALARM))) await chrome.alarms.create(ALARM,{periodInMinutes:2});
  await save(s,s.status,s.reason || 'Таймер активен');
}
chrome.action.onClicked.addListener(tab => enqueue(async () => {
  const s=await state();
  if (s.enabled) return stop(s,'Остановлено владельцем','OFF');
  if (!tab || !Number.isInteger(tab.id)) return stop(s,'Нет выбранной вкладки');
  let result;
  try {result=await chrome.tabs.sendMessage(tab.id,{type:'CHECK',lastAttempt:s.lastAttempt});}
  catch (_) {return stop(s,'Откройте чат Ночная приёмка MY_HOME 3.10.2 и обновите вкладку');}
  if (!result || result.status==='STOP') return stop(s,result ? result.reason : 'Нет ответа вкладки');
  s.tabId=tab.id;s.enabled=true;
  await chrome.alarms.create(ALARM,{periodInMinutes:2});
  await save(s,'ON','Проверки каждые 120 секунд');
  await check();
}));
chrome.alarms.onAlarm.addListener(alarm => {if (alarm.name===ALARM) enqueue(check);});
chrome.runtime.onStartup.addListener(() => enqueue(restore));
chrome.runtime.onInstalled.addListener(() => enqueue(restore));
enqueue(restore);
