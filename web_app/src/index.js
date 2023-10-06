import './scss/index.scss';
import spa_page from './spa.js';

document.addEventListener("DOMContentLoaded", function () {
  spa_page.init({ nav: { url: '/nav.json', parant: 'ul#menu' } })
});