// Reject duplicate keys and numbers that would change during serialization.
export function checkRewrite(raw, before) {
  function decimal(text) {
    const [mantissa, power = 0] = text.toLowerCase().split('e');
    const [whole, fraction = ''] = mantissa.replace(/^-/, '').split('.');
    const digits = (whole + fraction).replace(/^0+/, '');
    if (!digits) return text.startsWith('-') ? '-0' : '0';
    const significant = digits.replace(/0+$/, '');
    return significant + 'e' + (Number(power) - fraction.length + digits.length - significant.length);
  }
  function tokens(source) {
    return source.match(/"(?:[^"\\]|\\.)*"\s*:|"(?:[^"\\]|\\.)*"|-?\d+(?:\.\d+)?(?:[eE][+-]?\d+)?/g) || [];
  }
  const original = tokens(raw);
  for (const token of original) {
    if (token.startsWith('"')) continue;
    const value = Number(token);
    if ((Number.isInteger(value) && !Number.isSafeInteger(value)) ||
        !Number.isFinite(value) || decimal(token) !== decimal(JSON.stringify(value)))
      throw Error('Число вне точного диапазона');
  }
  if (original.length !== tokens(before).length) throw Error('Повтор ключа в параметрах');
}
