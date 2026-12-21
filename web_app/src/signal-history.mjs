export function plottable(node) {
  if (!node?.address.startsWith('l') || /\.color$|^file_list$/.test(node.type)) return false;
  if (!/\.text$/.test(node.type)) return true;
  return !!String(node.value ?? '').trim() && Number.isFinite(Number(node.value));
}

export function trimHistory(channel, now) {
  while (channel.samples.length && channel.samples[0].time <= now - 60000)
    channel.samples.shift();
}

export function record(channel, time, value, epoch) {
  if (!Number.isFinite(value)) {
    channel.invalid = true;
    return;
  }
  const samples = channel.samples;
  if (channel.invalid || epoch !== channel.epoch) channel.segment++;
  channel.invalid = false;
  channel.epoch = epoch;
  channel.raw = value;
  channel.last = { time, value: channel.discrete ? Number(value !== 0) : value, epoch: channel.segment };
  const previous = samples[samples.length - 1];
  if (previous && Math.floor(previous.time / 1000) === Math.floor(time / 1000)) samples.pop();
  samples.push(channel.last);
  if (samples.length > 60) samples.shift();
  trimHistory(channel, time);
}
