export function render_sub(this_page, json) {
  let manu_wrapper = this_page.getElementsByClassName('sub-menu')
  if (manu_wrapper.length == 0) {
    manu_wrapper = document.createElement('ul');
    manu_wrapper.classList.add('sub-menu');
  } else {
    manu_wrapper = manu_wrapper[0];
    manu_wrapper.innerHTML = '';
  }
  const here_url = window.location.href.split(window.location.host)[1];
  for (let item of json) {
    let li = document.createElement('li');
    let el_url = item.url
    if (el_url[0] != '/') {
      el_url = '/' + el_url;
    }
    let a = document.createElement('a');
    a.innerHTML = item.title;
    if (el_url == here_url) {
      li.classList.add('active');
    } else {
      a.href = el_url;
    }
    li.appendChild(a);

    manu_wrapper.appendChild(li);
  }


  this_page.insertBefore(manu_wrapper, this_page.getElementsByClassName('content')[0]);

}