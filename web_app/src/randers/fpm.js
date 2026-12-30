// Сохраняем штатные элементы формы, имена полей и обработчики команд.
export function layoutFpm(form, page, values) {
  function append(parent, tag, text) {
    const element = document.createElement(tag);
    element.textContent = text;
    parent.append(element);
    return element;
  }
  form.setAttribute('aria-label',page.title);
  const card = document.createElement('div');
  card.className = 'fpm-card';
  if (page.layout === 'slot-actions') {
    const row = append(card,'div','');
    row.className = 'mini_form_wrap fpm-actions';
    const finger = form.elements.namedItem('finger');
    const label = append(row,'label',page.data.find(f => f.name === 'finger').title);
    if (Number.isInteger(values.capacity)) finger.max = values.capacity - 1;
    label.append(finger);
    const buttons = [...form.querySelectorAll('[type=submit]')];
    for (const [index,action] of page.data.filter(f => f.vars).entries()) {
      const button = buttons[index];
      // Enter в номере слота не должен удалять запись.
      button.type = 'button';
      button.dataset.command = action.vars.command;
      if (action.vars.command === 0) {
        if (finger.min === '0' && !(values.capacity > 0)) button.disabled = true;
        const remove = button.onclick;
        button.onclick = event => {
          finger.required = true;
          if (finger.reportValidity()) remove.call(button, event);
        };
      }
      row.append(button);
    }
    form.onsubmit = event => event.preventDefault();
    if (page.data.some(f => f.name === 'slots')) {
      const status = append(card,'div',page.data.find(f => f.name === 'slots').title+' · ');
      form.slotList = append(status,'output',values.slots);
      status.className = 'fpm-status';
    }
  } else if (page.layout === 'led-grid') {
    const columns = page.types.led_control;
    const title = append(card,'div','');
    title.className = 'fpm-heading';
    append(title,'strong',page.title);
    const mode = page.data.find(f => f.name === 'mode');
    if (mode.update_name) title.append(form.children[page.data.indexOf(mode)]);
    else append(title,'span',mode.title+' · '+values.mode);
    const header = append(card,'div','');
    header.className = 'fpm-led fpm-columns';
    append(header,'span','Event');
    for (const col of columns) append(header,'span',col.title);
    for (const field of page.data.filter(f => f.type === 'led_control')) {
      const row = append(card,'div','');
      row.className = 'fpm-led';
      append(row,'strong',field.title);
      for (const col of columns) {
        const key = col.type==='parent' ? field.name : field.name+'_'+col.name;
        if (values[key] == null) return false;
        const input = form.elements.namedItem(key);
        input.setAttribute('aria-label',field.title+' · '+col.title);
        if (col.number) input.required = true;
        const label = append(row,'label','');
        append(label,'span',col.title);
        label.append(input);
      }
    }
  } else return;
  form.classList.add('fpm-form');
  form.replaceChildren(card);
}
