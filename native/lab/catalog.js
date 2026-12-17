// [label, glyph, terminals, drives an input]. Pad indices are saved in circuit JSON.
const labCatalog = {
  types: {
    button: ['Кнопка', '◉', 'OUT GND', true],
    sensor: ['Датчик ADC', '◒', 'VCC OUT GND', true],
    led: ['LED', '☀', 'IN GND'],
    relay: ['Реле', '⇆', 'VCC IN GND'],
    display: ['Индикатор', '▣', 'VCC IN GND'],
    motor: ['Вентилятор', '✣', 'VCC IN GND'],
    strip: ['Шкала LED', '▥', 'VCC IN GND'],
    servo: ['Сервопривод', '', 'VCC IN GND'],
    buzzer: ['Зуммер', '', 'VCC IN GND'],
    oled: ['OLED SSD1306', '', 'GND VCC SCL SDA'],
    bme280: ['BME280', '', 'GND VCC SCL SDA', true],
    bh1750: ['BH1750', '', 'GND VCC SCL SDA', true],
    mpu6050: ['MPU6050', '', 'GND VCC SCL SDA', true],
    light: ['Фоторезистор', '', 'VCC OUT GND', true],
    thermistor: ['NTC 10K', '', 'VCC OUT GND', true],
    soil: ['Влажность почвы', '', 'VCC OUT GND', true],
    sound: ['Микрофон', '', 'VCC OUT GND', true],
    hall: ['Датчик Холла', '', 'VCC OUT GND', true],
    flame: ['Пламя', '', 'VCC OUT GND', true],
    gas: ['Датчик газа', '', 'VCC OUT GND', true],
    rain: ['Дождь', '', 'VCC OUT GND', true],
    ir: ['ИК-барьер', '', 'VCC OUT GND', true],
    pir: ['Движение PIR', '', 'VCC OUT GND', true],
    tilt: ['Наклон', '', 'VCC OUT GND', true],
    touch: ['Касание TTP223', '', 'VCC OUT GND', true],
    reed: ['Геркон', '', 'OUT GND', true]
  },
  pins: ['3V3','1','2','13','3','4','5','6','GND','3V3','7','8','14','9','10','11','12','GND']
};
labBoards.esp32s3={name:'ESP32-S3 · Lab 18 (виртуальная)',pins:labCatalog.pins,inputs:[]};
const labUnits={
  bme280:v=>`${(v*100-40).toFixed(1)} °C`,
  bh1750:v=>`${Math.round(65535*v)}${tr(" лк")}`,
  mpu6050:v=>`${(v*4-2).toFixed(2)} g`,
  thermistor:v=>`${(v*145-20).toFixed(1)} °C`,
  sensor:v=>`ADC ${Math.round(v*4095)}`
};
