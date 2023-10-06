import { render_grid } from './grid.js'
import { render_form, render_command_form } from './form.js'
import { render_table } from './table.js'

const components = {
  grid: render_grid,
  form: render_form,
  command_form: render_command_form,
  group: render_group,
  table: render_table,
};

export function render_blk(pageName, data, values, url, level = -1) {
  const component = components[data.type];
  if (!component) {
    console.log('render_blk: no component for type', data.type);
    let blk = document.createElement('div');
    blk.innerHTML = `Компонент не найден: <b>${data.type}</b>`;
    return blk
  }
  return component(pageName, data, values, url, level + 1);
}

function render_group(pageName, data, values, url, level = 0) {
  let out = []
  for (let el of data['data']) {
    el.types = data.types
    out.push(render_blk(pageName, el, values, url, level + 1))
  }

  return out
}