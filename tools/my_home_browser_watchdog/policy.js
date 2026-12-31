'use strict';
var MyHomePolicy = (() => {
  const TARGET = /^\/g\/g-p-7af09a54f8808191b467e529fee705ef(?:-my-home)?\/c\/6b32cb4f-ae30-83eb-832b-b441f0077bf5\/?$/;
  const PREFIX = 'MY_HOME WATCHDOG:';
  const PROMPT = PREFIX + ' Проверь фактический статус production-релиза MY_HOME 3.10.2 по журналам и плану. Выполни ближайший незавершённый разрешённый этап и обязательные проверки. Не заканчивай обещанием продолжить. Не повторяй подтверждённые действия, не обходи блокировки, допуски OTA и запрет изменений отопления без действующего разрешения. Если нужен владелец, выполни доступные независимые проверки. Укажи доказательства результата и поставь ровно один статус отдельной последней строкой: WATCHDOG: CONTINUE (подтверждён прогресс и есть следующий разрешённый этап); WATCHDOG: DONE (все критерии приёмки подтверждены); WATCHDOG: BLOCKED (нет разрешённого шага, есть блокер или нет прогресса). Не добавляй пояснение на строке статуса.';
  function target(origin, path, title) {
    return origin === 'https://chatgpt.com' && TARGET.test(path) && typeof title === 'string' && title.trim().length > 0;
  }
  function decide(s) {
    if (!s.target) return {status:'STOP', reason:'Не тот чат'};
    if (s.active) return {status:'BUSY', reason:'Сессия выполняется'};
    if (s.dialog || s.draft || !s.idle || !s.key || !s.finalAfterUser)
      return {status:'WAIT', reason:'Нет безопасной готовности к отправке'};
    const lines = s.finalText.trim().split(/\r?\n/).map(x => x.trim()).filter(Boolean);
    const last = lines[lines.length - 1] || '';
    if (last === 'WATCHDOG: DONE' || last === 'WATCHDOG: BLOCKED')
      return {status:'STOP', reason:last};
    if (!s.priorWatchdog && lines.some(x => /^(Реальный блокер|BLOCKED_OWNER(?:_[A-Z]+)?)$/i.test(x)))
      return {status:'STOP', reason:'Ответ содержит реальный блокер'};
    if (s.priorWatchdog && last !== 'WATCHDOG: CONTINUE')
      return {status:'STOP', reason:'Нет подтверждённого статуса Watchdog'};
    if (s.key === s.lastAttempt) return {status:'WAIT', reason:'Команда для этого ответа уже отправлялась'};
    return {status:'READY', key:s.key};
  }
  return {target, decide, PREFIX, PROMPT};
})();
if (typeof module !== 'undefined') module.exports = MyHomePolicy;
