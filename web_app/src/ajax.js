import { arrayToQueryString } from './utils';

export function getXmlHttp() {
  var xmlhttp;
  try {
    xmlhttp = new ActiveXObject("Msxml2.XMLHTTP");
  } catch (e) {
    try {
      xmlhttp = new ActiveXObject("Microsoft.XMLHTTP");
    } catch (E) {
      xmlhttp = false;
    }
  }
  if (!xmlhttp && typeof XMLHttpRequest != 'undefined') {
    xmlhttp = new XMLHttpRequest();
  }
  return xmlhttp;
}

export function getPost(url, data, callback, type) {
  var xmlhttp = getXmlHttp();
  if (url[0] == '/') {
    url = url.substring(1);
  }
  if (!base_url || typeof (base_url) == "undefined") {
    var base_url = "/";
  }
  if (url.indexOf('http') == 0) base_url = '';

  xmlhttp.open(type || 'POST', base_url + url, true);
  xmlhttp.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');
  if (typeof (data) != "string") {
    data = arrayToQueryString(data);
  }
  xmlhttp.send(data);
  xmlhttp.onreadystatechange = function () {
    if (xmlhttp.readyState == 4) {
      if (xmlhttp.status == 200) {
        callback(xmlhttp.responseText);
      }
    }
  };
}