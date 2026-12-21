// Интервалы в шагах отсчитываются от предыдущей отправки. Единица — мс.
// У каждого сценария свои адреса, чтобы кеш WebSocket не скрывал первый выход.
const cases49 = [
  {
    name: 'AND, OR и XOR',
    rules: [
      ['a', 16, { operation: 0, input2: 'lq49v6b', addr_out: 'lq49v6and' }],
      ['a', 16, { operation: 1, input2: 'lq49v6b', addr_out: 'lq49v6or' }],
      ['a', 16, { operation: 2, input2: 'lq49v6b', addr_out: 'lq49v6xor' }]
    ],
    steps: [[0, 'a', 0], [250, 'b', 0], [250, 'a', 1], [250, 'b', 1], [250, 'a', 0], [250, 'b', 0]],
    outputs: { and: [255, 0], or: [255, 0], xor: [255, 0, 255, 0] },
    settle: 500
  },
  {
    name: 'RS и SR · одновременные запросы и удержание',
    rules: [
      ['s', 16, { operation: 3, input2: 'lq49v6r', addr_out: 'lq49v6rs' }],
      ['s', 16, { operation: 4, input2: 'lq49v6r', addr_out: 'lq49v6sr' }]
    ],
    // При R = 1 только SR реагирует на S = 1. Затем проверяем удержание обоих блоков.
    steps: [
      [0, 's', 0], [250, 'r', 1], [250, 's', 1], [250, 's', 0],
      [250, 'r', 0], [250, 's', 1], [250, 's', 0], [250, 'r', 1]
    ],
    outputs: { rs: [255, 0], sr: [255, 0, 255, 0] },
    settle: 500
  },
  {
    name: 'Сравнения · меньше, равно, больше',
    rules: [
      ['x', 16, { operation: 5, input2: 'lq49v6y', addr_out: 'lq49v6gt' }],
      ['x', 16, { operation: 6, input2: 'lq49v6y', addr_out: 'lq49v6lt' }],
      ['x', 16, { operation: 7, input2: 'lq49v6y', addr_out: 'lq49v6eq' }]
    ],
    steps: [[0, 'x', 4], [250, 'y', 5], [250, 'x', 5], [250, 'x', 6], [250, 'y', 6], [250, 'y', 7]],
    outputs: { gt: [255, 0], lt: [255, 0, 255], eq: [255, 0, 255, 0] },
    settle: 500
  },
  {
    name: 'TON, TOF и подавление дребезга · отмена и выдержка',
    rules: [
      ['sw', 15, { operation: 1, interval_ms: 900, low: 0, high: 1, addr_out: 'lq49v6ton' }],
      ['sw', 15, { operation: 2, interval_ms: 900, low: 0, high: 1, addr_out: 'lq49v6tof' }],
      ['sw', 15, { operation: 7, interval_ms: 900, low: 0, high: 1, addr_out: 'lq49v6deb' }]
    ],
    steps: [
      [0, 'sw', 0], [250, 'sw', 1], [250, 'sw', 0], [250, 'sw', 1],
      [1400, 'sw', 0], [250, 'sw', 1], [250, 'sw', 0]
    ],
    outputs: { ton: [255, 0], tof: [255, 0], deb: [255, 0] },
    settle: 1500
  },
  {
    name: 'Оба фронта и гистерезис · повтор и границы',
    rules: [
      ['edge', 15, { operation: 4, interval_ms: 0, low: 0, high: 1, addr_out: 'lq49v6rise' }],
      ['edge', 15, { operation: 5, interval_ms: 0, low: 0, high: 1, addr_out: 'lq49v6fall' }],
      ['edge', 15, { operation: 0, interval_ms: 0, low: 1, high: 3, addr_out: 'lq49v6hyst' }]
    ],
    steps: [[0, 'edge', 0], [250, 'edge', 3], [250, 'edge', 3], [250, 'edge', 2], [250, 'edge', 1], [250, 'edge', 0]],
    outputs: { rise: [255], fall: [255], hyst: [255, 0] },
    settle: 500
  },
  {
    name: 'Пропадание данных, восстановление и ограничение частоты',
    rules: [
      ['data', 15, { operation: 6, interval_ms: 900, low: 0, high: 1, addr_out: 'lq49v6alarm' }],
      ['data', 15, { operation: 8, interval_ms: 900, low: 0, high: 1, addr_out: 'lq49v6rate' }]
    ],
    steps: [[0, 'data', 10], [250, 'data', 11], [250, 'data', 12], [1500, 'data', 13], [250, 'data', 14]],
    outputs: { alarm: [255, 0, 255], rate: [10, 13] },
    settle: 1500
  },
  {
    name: 'Нулевой интервал · задержки, дребезг и импульс',
    rules: [
      ['zero', 15, { operation: 1, interval_ms: 0, low: 0, high: 1, addr_out: 'lq49v6on0' }],
      ['zero', 15, { operation: 2, interval_ms: 0, low: 0, high: 1, addr_out: 'lq49v6off0' }],
      ['zero', 15, { operation: 7, interval_ms: 0, low: 0, high: 1, addr_out: 'lq49v6deb0' }],
      ['zero', 15, { operation: 3, interval_ms: 0, low: 0, high: 1, addr_out: 'lq49v6p0' }]
    ],
    steps: [[0, 'zero', 0], [300, 'zero', 1], [300, 'zero', 0]],
    outputs: { on0: [255, 0], off0: [255, 0], deb0: [255, 0], p0: [] },
    settle: 600
  }
];
