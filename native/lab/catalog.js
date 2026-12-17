// [label, glyph, terminals, drives an input]. Pad indices are saved in circuit JSON.
const labCatalog = {
  types: {
    button: ['Кнопка', '◉', 'OUT GND', true],
    sensor: ['Датчик ADC', '◒', 'VCC OUT GND', true],
    led: ['LED', '☀', 'IN GND'],
    relay: ['Реле', '⇆', 'VCC IN GND'],
    display: ['Индикатор', '▣', 'VCC IN GND'],
    motor: ['Вентилятор', '✣', 'VCC IN GND'],
    strip: ['Шкала LED', '▥', 'VCC IN GND']
  },
  pins: ['3V3','1','2','13','3','4','5','6','GND','3V3','7','8','14','9','10','11','12','GND']
};
