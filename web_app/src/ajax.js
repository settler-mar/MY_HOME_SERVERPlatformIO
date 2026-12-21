import { arrayToQueryString } from './utils';

const DEFAULT_TIMEOUT = 10000;
// ESP32 WebServer handles one HTTP request at a time. Bursts of parallel
// XHR from the SPA (nav, pages, values, tpls, …) occasionally lose TCP
// connects with net::ERR_ADDRESS_UNREACHABLE. One silent retry with a tiny
// back-off hides this without noisy user-facing errors.
const RETRIES_ON_NETWORK = 2;
const RETRY_BACKOFF_MS = 400;

export function getPost(url, data, callback, type, errCb, retries = RETRIES_ON_NETWORK) {
  const body = typeof data === 'string' ? data : arrayToQueryString(data);
  if (process.env.NODE_ENV === 'development') {
    // Legacy forms clear their loading state only in the response callback.
    const onError = errCb || (body ? status => {
      const reason = status ? 'HTTP ' + status : 'нет связи';
      callback(JSON.stringify({ msg: 'Изменения не сохранены — ' + reason }));
    } : undefined);
    return require('./dev/device').request(url, body, callback, onError);
  }
  let normalized = url;
  if (normalized[0] === '/') normalized = normalized.substring(1);
  if (normalized.indexOf('http') !== 0) normalized = '/' + normalized;

  const attempt = (left) => {
    const x = new XMLHttpRequest();
    x.open(type || 'POST', normalized, true);
    x.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');
    x.timeout = DEFAULT_TIMEOUT;
    x.onreadystatechange = () => {
      if (x.readyState !== 4) return;
      if (x.status === 200) callback(x.responseText);
      else if (x.status === 0 && left > 0)
        setTimeout(() => attempt(left - 1), RETRY_BACKOFF_MS);
      else errCb && errCb(x.status, x.responseText);
    };
    x.ontimeout = () => {
      if (left > 0) setTimeout(() => attempt(left - 1), RETRY_BACKOFF_MS);
      else errCb && errCb(0, 'timeout');
    };
    x.onerror = () => {
      if (left > 0) setTimeout(() => attempt(left - 1), RETRY_BACKOFF_MS);
      else errCb && errCb(0, 'network');
    };
    x.send(body);
    return x;
  };
  return attempt(retries);
}
