import './scss/index.scss';
import spa_page from './spa.js';

function pageMenu() {
  const button = document.getElementById('page-menu');
  const menu = document.getElementById('menu');
  if (!button || !menu) return;
  function toggle(open) {
    button.setAttribute('aria-expanded', open);
    const listen = open ? 'addEventListener' : 'removeEventListener';
    document[listen]('click', dismiss, true);
    document[listen]('focusin', dismiss, true);
    window[listen]('keydown', escape, true);
  }
  function dismiss(event) {
    if (button.contains(event.target)) return;
    if (!menu.contains(event.target) || (event.type === 'click' && event.target.closest('a'))) toggle(false);
  }
  function escape(event) {
    if (event.key !== 'Escape') return;
    event.stopPropagation();
    toggle(false);
    button.focus();
  }
  button.onclick = () => toggle(button.getAttribute('aria-expanded') !== 'true');
}

function pageView() {
  const width = document.getElementById('page-width');
  const screen = document.getElementById('page-screen');
  if (!width || !screen) return;
  const root = document.documentElement;
  const message = screen.nextElementSibling;
  const key = 'my-home.wide';
  let wide = false;
  try { wide = localStorage.getItem(key) === '1'; } catch {}
  const wrapper = document.querySelector('.wrapper');
  function setWidth(value) {
    root.classList.toggle('wide-page', value);
    width.setAttribute('aria-pressed', value);
    width.title = value ? 'Вернуть обычную ширину' : 'Растянуть страницу на всю ширину';
  }
  setWidth(wide);
  width.onclick = () => {
    wide = !root.classList.contains('wide-page');
    setWidth(wide);
    try { localStorage.setItem(key, wide ? '1' : '0'); } catch {}
  };
  function sync() {
    const fallback = wrapper.classList.contains('window-view');
    const active = document.fullscreenElement === root || fallback;
    if (active === (screen.getAttribute('aria-pressed') === 'true')) return;
    screen.setAttribute('aria-pressed', active);
    screen.title = active ? 'Выйти из полноэкранного режима' : 'На весь экран';
    screen.lastChild.textContent = active ? 'Выйти' : 'На весь экран';
    message.textContent = fallback ? 'Браузер разрешил только размер окна' : '';
    setWidth(active || wide);
  }
  function exitWindow() {
    wrapper.classList.remove('window-view');
    document.removeEventListener('keydown', escape, true);
    sync();
  }
  function escape(event) {
    if (event.key !== 'Escape' || document.fullscreenElement ||
        document.querySelector('dialog[open], .network.expanded, .automation-editor.expanded')) return;
    event.stopPropagation();
    exitWindow();
  }
  document.addEventListener('fullscreenchange', sync);
  screen.onclick = async () => {
    if (wrapper.classList.contains('window-view')) return exitWindow();
    if (document.fullscreenElement === root) return document.exitFullscreen();
    try {
      await root.requestFullscreen();
    } catch {
      wrapper.classList.add('window-view');
      document.addEventListener('keydown', escape, true);
      sync();
    }
  };
}

document.addEventListener("DOMContentLoaded", function () {
  pageMenu();
  pageView();
  if (process.env.NODE_ENV === 'development') require('./dev/panel').mount();
  spa_page.init({ nav: { url: '/nav.json', parant: 'ul#menu' } })
});
