// Samples are ordered by time in milliseconds. The caller owns the history.
export function drawHistory(canvas, samples, now, series, max, unit, options = {}) {
  const width = canvas.clientWidth, height = canvas.clientHeight;
  const ctx = canvas.getContext('2d');
  if (!ctx || width < 130 || height < 70) return;
  const ratio = window.devicePixelRatio || 1;
  const w = Math.round(width * ratio), h = Math.round(height * ratio);
  if (canvas.width !== w) canvas.width = w;
  if (canvas.height !== h) canvas.height = h;
  ctx.setTransform(w / width, 0, 0, h / height, 0, 0);
  ctx.fillStyle = '#fff';
  ctx.fillRect(0, 0, width, height);

  const windowMs = (options.seconds || 300) * 1000;
  const start = now - windowMs;
  const inWindow = s => s.time >= start && s.time <= now;
  const visible = samples.filter(inWindow);
  let min = 0;
  if (options.discrete) {
    max = 1;
  } else if (options.seconds) {
    min = Infinity;
    max = -Infinity;
    for (const channel of series) {
      for (const s of channel.samples) {
        if (!inWindow(s) || !Number.isFinite(s.value)) continue;
        min = Math.min(min, s.value);
        max = Math.max(max, s.value);
      }
    }
    if (min >= max) {
      min = Math.min(0, min);
      max = Math.max(0, max);
      if (max === min) max = 1;
    }
  } else if (!(max > 0)) {
    max = 1;
    for (const { key } of series)
      for (const s of visible)
        if (Number.isFinite(s[key])) max = Math.max(max, s[key]);
    const step = 10 ** Math.floor(Math.log10(max));
    max = Math.ceil(max / step) * step;
  }

  // Keep the time scale aligned across charts with different units.
  const left = 62, right = width - 6, top = 10, bottom = height - 24;
  ctx.font = '12px sans-serif';
  ctx.fillStyle = '#526779';
  ctx.textAlign = 'right';
  ctx.textBaseline = 'middle';
  ctx.setLineDash([]);
  ctx.lineWidth = 1;
  ctx.strokeStyle = '#d9e3e9';
  ctx.beginPath();
  const ticks = options.discrete ? 1 : height >= 120 ? 4 : 2;
  for (let i = 0; i <= ticks; i++) {
    const y = bottom - (bottom - top) * i / ticks;
    ctx.moveTo(left, y);
    ctx.lineTo(right, y);
    const value = min + (max - min) * (i / ticks);
    ctx.fillText(Number(value.toPrecision(7)) + (i === ticks ? ' ' + unit : ''), left - 7, y, left - 8);
  }
  const intervals = options.seconds ? 6 : 5;
  for (let i = 0; i <= intervals; i++) {
    const x = left + (right - left) * i / intervals;
    ctx.moveTo(x, top);
    ctx.lineTo(x, bottom);
    if (i > 0 && i < intervals && width < (options.seconds ? 450 : 390)) continue;
    ctx.textAlign = i === intervals ? 'right' : 'center';
    const offset = options.seconds ? (intervals - i) * options.seconds / intervals + ' с' : (5 - i) + ' мин';
    ctx.fillText(i === intervals ? (options.paused ? 'пауза' : 'сейчас') : '−' + offset, x, height - 9);
  }
  ctx.stroke();

  series.forEach(({ key = 'value', color, dashed, dash, label, samples: points }, index) => {
    ctx.strokeStyle = ctx.fillStyle = color;
    ctx.lineWidth = 2;
    ctx.setLineDash(dash || ((dashed ?? index === 1) ? [5, 3] : []));
    ctx.beginPath();
    let previous, lastX, lastY;
    const size = index === 0 ? 5 : 4;
    for (const s of points || visible) {
      if (!inWindow(s)) continue;
      const value = s[key];
      if (!Number.isFinite(value) || value < min || value > max) {
        previous = undefined;
        continue;
      }
      const x = left + (right - left) * (s.time - start) / windowMs;
      const y = bottom - (bottom - top) * (value - min) / (max - min);
      if (!previous || (points ? s.epoch !== previous.epoch : s.time - previous.time > 7500)) {
        ctx.moveTo(x, y);
        ctx.fillRect(x - size / 2, y - size / 2, size, size);
      } else {
        if (options.discrete) ctx.lineTo(x, lastY);
        ctx.lineTo(x, y);
      }
      previous = s;
      lastX = x;
      lastY = y;
    }
    ctx.stroke();
    if (previous && label != null) {
      ctx.textAlign = lastX < left + 30 ? 'left' : 'right';
      ctx.fillText(String(label), lastX, lastY < top + 16 ? lastY + 10 : lastY - 10);
    }
  });
}
