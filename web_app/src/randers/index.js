import { render_grid } from './grid.js'
import { render_form, render_command_form } from './form.js'
import { burnerStats } from './opentherm.js'
import { render_table } from './table.js'

const components = {
  grid: render_grid,
  form: render_form,
  command_form: render_command_form,
  group: render_group,
  table: render_table,
};

// Lazy-loaded renderers. The module is fetched only when a page of that type is opened.
const lazyLoaders = {
  ha_discovery: () => import(/* webpackChunkName: "ha_discovery" */ './ha_discovery.js').then(m => m.render_ha_discovery),
};

export function render_blk(pageName, data, values, url, level = -1) {
  const component = components[data.type];
  if (component) return component(pageName, data, values, url, level + 1);

  const lazy = lazyLoaders[data.type];
  if (lazy) {
    const placeholder = document.createElement('div');
    placeholder.className = 'lazy-loading';
    placeholder.innerText = 'Загрузка...';
    const self = this;
    lazy().then(fn => {
      components[data.type] = fn;
      const built = fn.call(self, pageName, data, values, url, level + 1);
      placeholder.replaceWith(Array.isArray(built) ? built[0] : built);
    }).catch(err => {
      placeholder.className = 'lazy-error';
      placeholder.innerText = 'Не удалось загрузить компонент: ' + data.type;
      console.error(err);
    });
    return placeholder;
  }

  console.log('render_blk: no component for type', data.type);
  let blk = document.createElement('div');
  blk.innerHTML = `Компонент не найден: <b>${data.type}</b>`;
  return blk;
}

function render_group(pageName, data, values, url, level = 0) {
  let out = []
  for (let el of data['data']) {
    el.types = data.types
    const block = render_blk(pageName, el, values, url, level + 1);
    if (el.type === 'form' && !block.childElementCount) continue;
    out.push(block);
  }

  if (data.url === '/opentherm' && values.burner_stats) {
    const panel = burnerStats(values.burner_stats);
    if (panel) out.splice(1, 0, panel);
  }
  return out
}
