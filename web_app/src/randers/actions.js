// Объединяем только соседние команды в пределах одной секции.
export function groupActions(form) {
  const controls = [...form.children].flatMap(el =>
    el.classList.contains('form-section') ? [...el.children] : [el]);
  for (const first of controls) {
    if (!first.parentElement || !first.hasAttribute('data-action-group')) continue;
    const labels = [];
    for (let item = first; item?.hasAttribute('data-action-group'); item = item.nextElementSibling)
      labels.push(item);
    if (labels.length < 2) continue;
    const row = document.createElement('div');
    row.className = 'action-row';
    first.before(row);
    let group = row;
    for (const label of labels) {
      const { actionGroup } = label.dataset;
      if (actionGroup && group.getAttribute('aria-label') !== actionGroup) {
        group = document.createElement('fieldset');
        group.setAttribute('aria-label', actionGroup);
        const legend = document.createElement('legend');
        legend.textContent = actionGroup;
        group.append(legend);
        row.append(group);
      }
      if (!actionGroup) group = row;
      const control = label.querySelector('input');
      if (control.type === 'submit' || control.type === 'button') {
        group.append(control);
        label.remove();
      } else {
        label.removeAttribute('data-action-group');
        label.classList.add('action-field');
        group.append(label);
      }
    }
  }
}
