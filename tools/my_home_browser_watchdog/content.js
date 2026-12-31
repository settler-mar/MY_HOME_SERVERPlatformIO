'use strict';
(() => {
  const policy = MyHomePolicy;
  const $ = selector => [...document.querySelectorAll(selector)].filter(visible);
  function visible(e) {
    const rect = e.getBoundingClientRect();
    return rect.width > 0 && rect.height > 0 && getComputedStyle(e).visibility !== 'hidden';
  }
  const normalize = text => text.replace(/\s+/g, ' ').trim();
  function snapshot(lastAttempt, allowOwnedDraft = false) {
    const editors = $('[contenteditable="true"][data-composer-markdown][role="textbox"]');
    const buttons = $('button[data-composer-primary-action]');
    const editor = editors.length === 1 ? editors[0] : null;
    const primary = buttons.length === 1 ? buttons[0] : null;
    const label = primary ? primary.getAttribute('aria-label') || '' : '';
    const active = /^(Остановить|Stop|Stop generating)$/i.test(label);
    const send = /^(Отправить|Отправить сообщение|Send|Send message)$/i.test(label);
    const idle = send || /^(Начать голосовой разговор|Start voice (conversation|mode))$/i.test(label);
    const draft = editor ? normalize(editor.innerText) : '';
    const ownDraft = allowOwnedDraft && draft === normalize(policy.PROMPT);
    const headings = [...document.querySelectorAll('h4')];
    const userHead = headings.filter(e => /^(Вы сказали:|You said:)/i.test(e.textContent.trim())).pop();
    const user = userHead && userHead.parentElement;
    const final = [...document.querySelectorAll('[data-final-response][data-chatgpt-assistant-response]')].pop();
    const key = final ? final.getAttribute('data-content-search-unit-key') : null;
    const finalAfterUser = !!(final && user && (user.compareDocumentPosition(final) & Node.DOCUMENT_POSITION_FOLLOWING));
    const state = {
      target: policy.target(location.origin, location.pathname, document.title),
      active, idle: !!(idle && editor && primary),
      dialog: !!$('[role="dialog"],[role="alertdialog"]').length,
      draft: !!(editor && ((draft && !ownDraft) || editor.querySelector('img,video,[contenteditable="false"]'))),
      key, finalAfterUser, finalText: final ? final.innerText : '',
      priorWatchdog: !!(user && user.innerText.includes(policy.PREFIX)), lastAttempt
    };
    return {state, editor, primary, send, ownDraft};
  }
  const pause = ms => new Promise(resolve => setTimeout(resolve, ms));
  let busy = false;
  async function send(expectedKey) {
    if (busy) return {status:'NO_SEND', reason:'Предыдущая операция выполняется'};
    busy = true;
    try {
      const first = snapshot(null);
      const decision = policy.decide(first.state);
      if (decision.status !== 'READY' || decision.key !== expectedKey)
        return {status:'NO_SEND', reason:'Состояние изменилось'};
      first.editor.focus();
      if (!document.execCommand('insertText', false, policy.PROMPT))
        return {status:'STOP', reason:'Поле ввода не приняло команду'};
      // Wait for the composer to enable the Send button after editing.
      for (let i=0; i<15; i++) {
        await pause(100);
        const current = snapshot(null, true);
        const next = policy.decide(current.state);
        if (next.status !== 'READY' || next.key !== expectedKey || !current.ownDraft)
          return {status:'STOP', reason:'Состояние изменилось после ввода. Проверь черновик.'};
        if (!current.send || current.primary.disabled || current.primary.getAttribute('aria-disabled') === 'true') continue;
        current.primary.click();
        // Never click Send a second time, even if the result is uncertain.
        for (let j=0; j<30; j++) {
          await pause(100);
          if (snapshot(null).state.active) return {status:'SENT', reason:'Чат перешёл в состояние выполнения'};
        }
        return {status:'STOP', reason:'Отправка не подтверждена. Повтор запрещён.'};
      }
      return {status:'STOP', reason:'Кнопка отправки не появилась. Проверь черновик.'};
    } finally { busy = false; }
  }
  chrome.runtime.onMessage.addListener((message, sender, reply) => {
    if (sender.id !== chrome.runtime.id) return false;
    if (message.type === 'CHECK') {
      const current = snapshot(message.lastAttempt || null);
      reply(policy.decide(current.state));
      return false;
    }
    if (message.type === 'SEND') {
      send(message.key).then(reply).catch(() => reply({status:'STOP',reason:'Ошибка отправки. Повтор запрещён.'}));
      return true;
    }
    return false;
  });
})();
