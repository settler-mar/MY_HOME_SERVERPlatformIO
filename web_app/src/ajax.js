import { arrayToQueryString } from './utils';

const DEFAULT_TIMEOUT = 10000;
// Only retry reads. A lost reply can follow a completed command.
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
  if (body && type !== 'GET' && /^\/?(?:rewriter-|gpio|my_485|my_home_link|config$)/.test(url.replace(location.origin, '')))
    require('./form-ports.mjs').resetPorts();
  let normalized = url;
  if (normalized[0] === '/') normalized = normalized.substring(1);
  if (normalized.indexOf('http') !== 0) normalized = '/' + normalized;

  const attempt = (left) => {
    const x = new XMLHttpRequest();
    x.open(type || 'POST', normalized, true);
    x.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');
    x.timeout = DEFAULT_TIMEOUT;
    let finished = false;
    const finish = (status, response) => {
      if (finished) return;
      finished = true;
      if (status === 200) callback(response);
      else if (status === 0 && left > 0)
        setTimeout(() => attempt(left - 1), RETRY_BACKOFF_MS);
      else if (errCb) errCb(status, response);
    };
    x.onreadystatechange = () => {
      if (x.readyState === 4) finish(x.status, x.responseText);
    };
    x.ontimeout = () => finish(0, 'timeout');
    x.onerror = () => finish(0, 'network');
    x.send(body);
    return x;
  };
  return attempt(type === 'GET' ? retries : 0);
}
