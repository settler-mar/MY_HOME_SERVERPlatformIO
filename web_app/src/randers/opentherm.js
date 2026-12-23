const count = value => Number.isSafeInteger(value) && value >= 0;
const duration = seconds => {
  if (!count(seconds)) return '—';
  const hours = Math.floor(seconds / 3600);
  const minutes = Math.floor(seconds / 60) % 60;
  return (hours ? hours + ' ч ' : '') + minutes + ' мин ' + String(seconds % 60).padStart(2, '0') + ' с';
};

export function burnerStats(stats) {
  if (!stats || ![0, 1].includes(stats.status_fresh) ||
      ![stats.observed_starts, stats.observed_cycles, stats.short_cycles, stats.incomplete, stats.observed_s].every(count))
    return null;

  const panel = document.createElement('section');
  panel.className = 'system-panel';
  panel.innerHTML = `<details open>
    <summary>Горелка · с запуска контроллера</summary>
    <div class="sys-rows"></div>
    <small>Снимок при открытии страницы. Время и среднее учитывают только полные циклы.</small>
  </details>`;
  const rows = panel.querySelector('.sys-rows');
  if (!stats.status_fresh) {
    const note = document.createElement('div');
    note.className = 'sys-note';
    note.textContent = 'Нет свежего статуса котла. Показаны накопленные данные.';
    rows.before(note);
  }
  function row(name, text) {
    const line = document.createElement('div');
    const result = document.createElement('strong');
    line.textContent = name;
    result.textContent = text;
    line.appendChild(result);
    rows.appendChild(line);
  }
  row('Пуски', stats.observed_starts);
  row('Полные циклы', stats.observed_cycles);
  row('Короче 3 мин', stats.short_cycles);
  row('Неполные фрагменты', stats.incomplete);
  row('Горение за полные циклы', duration(stats.observed_s));
  row('Средний цикл', duration(stats.avg_s));
  row('Последний полный цикл', duration(stats.last_s));
  row('Текущий цикл с известным началом', duration(stats.status_fresh ? stats.current_s : null));
  row('Минимальный цикл', duration(stats.min_s));
  row('Максимальный цикл', duration(stats.max_s));
  const percent = value => Number.isFinite(value) && value >= 0 && value <= 100
    ? value.toLocaleString('ru-RU', {maximumFractionDigits: 2}) + ' %' : '—';
  row('Минимальная модуляция при пламени', percent(stats.min_modulation));
  row('Максимальная модуляция при пламени', percent(stats.max_modulation));
  for (const [name, value] of [['Только отопление', stats.ch_cycles], ['Только ГВС', stats.dhw_cycles],
    ['Смешанные циклы', stats.mixed_cycles], ['Режим не определён', stats.unknown_cycles]])
    row(name, count(value) ? value : '—');
  return panel;
}
