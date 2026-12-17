// Static text and runtime messages share the same offline dictionary.
const language=document.getElementById('lang');
let english=false;
try{english=localStorage.getItem('npp.lab.language')==='en'}catch{}
const requested=new URLSearchParams(location.search).get('lang');
if(['ru','en'].includes(requested))english=requested==='en';
language.value=english?'en':'ru';
document.documentElement.lang=language.value;
language.onchange=()=>{
  try{localStorage.setItem('npp.lab.language',language.value)}catch{}
  const url=new URL(location.href);
  url.searchParams.set('lang',language.value);
  location.replace(url);
};
const dictionary={
  'Вращение: мышь, касание или стрелки · Масштаб: колесо или + / −':'Rotate: drag, touch or arrow keys · Zoom: wheel or + / −',
  'ESP · лаборатория виртуальной периферии':'ESP · Virtual peripheral lab',
  'Монтажный стол':'Workbench','Анализатор сигналов':'Signal analyzer',
  'Плата':'Board','Плата ESP':'ESP board','Схема производителя ↗':'Manufacturer guide ↗',
  'Увеличить модель':'Inspect model','Закрыть ×':'Close ×','Логика выходов':'Output logic',
  'Входы → выходы':'Inputs → outputs','Мигание · 1 Гц':'Blink · 1 Hz',
  'ADC → мощность':'ADC → power','Ручные GPIO':'Manual GPIO','Запись N++ HAL':'N++ HAL trace',
  'Пример':'Example','Очистить':'Clear','✣ Охлаждение':'✣ Cooling','Отменить':'Undo',
  'Повторить':'Redo','I²C · Метеостанция':'I²C · Weather station','Сохранить':'Save',
  'Открыть':'Open','Загрузить NDJSON':'Load NDJSON','Модули':'Modules',
  'Поиск · OLED, реле…':'Search · OLED, relay…','Найти модуль':'Find a module',
  'Соединения':'Connections','Нажмите кнопку на модуле слева — загорится LED.':'Press the button on the left to light the LED.',
  'МОНИТОР · 6 СЕК':'MONITOR · 6 SEC','Номер GPIO':'GPIO number','Живой график сигнала':'Live signal chart',
  'Провод: нажмите два контакта или протяните между ними. Щелчок по проводу удаляет его. Перемещайте модули за заголовок. Esc отменяет соединение.':'Click two contacts or drag between them to wire. Click a wire to remove it. Drag module headers to move them. Esc cancels wiring.',
  'В режиме «Входы → выходы» любой активный вход включает выходы. Для датчика порог — 2048. В ручном режиме нажимайте GPIO под платой.':'In Inputs → outputs, any active input drives the outputs. The sensor threshold is 2048. In manual mode use the GPIO buttons below the board.',
  'Модели Blender · учебные схемы без расчёта токов и эмуляции процессора. Сверяйте ревизию и назначение GPIO по документации. Служебные выводы недоступны. Питание модулей условное, 3,3 В. Ничего не отправляется на устройство.':'Blender models · Educational circuits without current or CPU simulation. Check revision and GPIO assignments in the hardware guide. Reserved pins are unavailable. Module supply is conceptual (3.3 V). Nothing is sent to a device.',
  'Кнопка → LED':'Button → LED','Датчик ADC':'ADC sensor','PWM / яркость':'PWM / brightness',
  'Журнал N++':'N++ trace','Импорт NDJSON':'Import NDJSON','Виртуальная плата':'Virtual board',
  'Схематичная виртуальная плата с GPIO13 и GPIO14':'Virtual board schematic with GPIO13 and GPIO14',
  '*целевой профиль, не измерение':'*target profile, not a measurement','Вход':'Input','Выход':'Output',
  'Время':'Time','мс':'ms','Логический анализатор':'Logic analyzer','● Вход / ADC':'● Input / ADC',
  'График входного и выходного сигнала':'Input and output signals','▶ Воспроизвести':'▶ Play',
  'Сначала':'Reset','Экспорт событий':'Export events','Позиция':'Position','Кнопка':'Button',
  'Нажата (виртуально)':'Pressed (virtual)','Амплитуда ADC':'ADC amplitude','Порог':'Threshold',
  'Частота, Гц':'Frequency, Hz','Заполнение, %':'Duty cycle, %','Пример логики':'Example logic',
  'Журнал переходов':'Transition log','Время, мс':'Time, ms','Событие':'Event','Значение':'Value',
  'Это модель поведения периферии, а не эмулятор Xtensa или электрической схемы. ADC и PWM вычисляются программно; Wi-Fi, BLE и реальное устройство здесь не запускаются. Импорт журнала принимает только GPIO-события N++ host HAL.':'Behavioral peripheral model. ADC and PWM are computed in software. No CPU, electrical, Wi-Fi or BLE simulation. Trace playback uses N++ host HAL GPIO events.',
  'Журнал больше 2 МБ':'Trace exceeds 2 MB','Нужно 1–10000 событий':'Expected 1–10000 events',
  'Неверное время / событие':'Invalid time or event','Неверное GPIO-событие':'Invalid GPIO event',
  'Цифровой вход GPIO 13 и выход GPIO 14. Три виртуальных цикла.':'Digital input GPIO 13 and output GPIO 14. Three virtual cycles.',
  'Треугольный сигнал ADC (0–4095) и цифровой пороговый выход.':'Triangle ADC signal (0–4095) and digital threshold output.',
  'Виртуальный импульсный сигнал. Частота и заполнение регулируются.':'Virtual pulse train with adjustable frequency and duty cycle.',
  'Воспроизведение GPIO13 / GPIO14 из импортированного журнала.':'Replay GPIO13 / GPIO14 from the imported trace.',
  'Реле':'Relay','Индикатор':'Voltmeter','Вентилятор':'Fan','Шкала LED':'LED bar',
  'Сервопривод':'Servo','Зуммер':'Buzzer','Фоторезистор':'Photoresistor','Влажность почвы':'Soil moisture',
  'Микрофон':'Microphone','Датчик Холла':'Hall sensor','Пламя':'Flame','Датчик газа':'Gas sensor',
  'Дождь':'Rain','ИК-барьер':'IR gate','Движение PIR':'PIR motion','Наклон':'Tilt','Касание TTP223':'Touch TTP223','Геркон':'Reed switch',
  'Схема восстановлена':'Circuit restored','Неизвестная плата':'Unknown board','Ошибка режима GPIO':'Invalid GPIO mode',
  'Нужно от 0 до 6 модулей':'Expected 0 to 6 modules','Ошибка модуля':'Invalid module','Несовместимые контакты':'Incompatible contacts',
  'Соедините контакт модуля с платой.':'Connect a module terminal to the board.',
  'GPIO занят. Выберите другой сигнальный контакт.':'GPIO in use. Choose another pin.',
  'Выберите второй контакт. Esc — отмена.':'Choose the second contact. Esc cancels.',
  'Соединение отменено':'Connection cancelled','Провод снят':'Wire removed','Отпустите провод на контакте.':'Drop the wire on a terminal.',
  'Переключить кнопку':'Toggle input','Сигнал ADC':'ADC signal','Нет проводов':'No wires',
  'Нет датчика I²C':'No I²C sensor','● Запущено':'● Running','Ⅱ Пауза':'Ⅱ Pause','▶ Старт':'▶ Start',
  'Нет свободного места. Передвиньте или удалите модуль.':'Out of space. Move or remove a module.',
  'OUT или IN → GPIO, GND → GND, VCC → 3V3.':'OUT or IN → GPIO, GND → GND, VCC → 3V3.',
  'Нажмите красную кнопку слева.':'Press the red button on the left.',
  'Двигайте ползунок ADC: скорость вентилятора и шкала меняются вместе.':'Move the ADC slider to change fan speed and the LED bar.',
  'Датчики и OLED делят SDA и SCL. Измените температуру или освещённость.':'Sensors and OLED share SDA and SCL. Adjust temperature or light.',
  'Добавьте модули из списка.':'Add modules from the list.','Файл больше 2 МБ':'File exceeds 2 MB',
  'Схема открыта':'Circuit opened','Нет записей gpio_write для выбранной платы':'No gpio_write events for this board',
  'Схема восстановлена. Нажмите «Пример» для демонстрации.':'Circuit restored. Click Example for a demo.',
  'по таблице производителя':'manufacturer header table','учебная разводка':'educational layout',
  'J1 развёрнут в два ряда':'J1 shown as two rows','Нет: ':'Missing: ','Ошибка: ':'Error: ',
  'Повтор журнала. Подключите IN к GPIO ':'Trace playback. Connect IN to GPIO ',
  ' · только вход':' · input only',' В':' V',' лк':' lx','контактов':'pins',
  'ESP8285 · ESP-01M · адаптер':'ESP8285 · ESP-01M · adapter',
  'ESP32-S3 · Lab 18 (виртуальная)':'ESP32-S3 · Lab 18 (virtual)'
};
function tr(text){return english&&Object.hasOwn(dictionary,text)?dictionary[text]:text}
if(english){
  const walker=document.createTreeWalker(document.querySelector('main'),NodeFilter.SHOW_TEXT);
  while(walker.nextNode()){
    const node=walker.currentNode, text=node.data.trim();
    if(Object.hasOwn(dictionary,text))node.data=node.data.replace(text,tr(text));
  }
  for(const el of document.querySelectorAll('[aria-label],[placeholder]')){
    for(const attr of ['aria-label','placeholder'])if(el.hasAttribute(attr))el.setAttribute(attr,tr(el.getAttribute(attr)));
  }
}
