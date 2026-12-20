import './scss/index.scss';
import spa_page from './spa.js';

document.addEventListener("DOMContentLoaded", function () {
  if (process.env.NODE_ENV === 'development') require('./dev/panel').mount();
  spa_page.init({ nav: { url: '/nav.json', parant: 'ul#menu' } })
});