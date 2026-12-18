# Virtual Lab · ESP32-S3

## Запуск

- Веб-версия запускается из `esp_lab.html`. Интернет не требуется.
- В Windows запустите `Start-ESP-Lab.cmd` с установленным Python 3.10+ и Tk.
- В Linux выполните `python3 esp_lab.py`. Требуется пакет Tk для Python.
- Полный монтажный стол находится в [репозитории](https://github.com/fanxcz/npp/tree/main/native). Скачайте проект и откройте `native/virtual_lab.html` вместе с каталогом `lab`.

## Проверка платы

1. В режиме GPIO нажмите на вывод 5. Цифра справа показывает уровень.
2. Выберите Blink. GPIO 4 меняет состояние через каждые 500 мс модельного времени. Остановите Run и проверьте переходы шагами по 50 мс.
3. Выберите ADC → GPIO 4. При значении 2048 и выше вывод переключается в 1.
4. Удерживайте BOOT флажком и нажмите RESET. В режиме ROM DOWNLOAD управление выходами отключено. Снимите BOOT и снова нажмите RESET.
5. Сохраните NDJSON. Для повторного просмотра подключите светодиод к GPIO 4 и GND на монтажном столе и импортируйте журнал. Для прямого управления выберите ESP32-S3 DevKitC-1, раскройте «Управление платой», выберите логику «ESP32-S3 · С панели». Держите панель открытой для хода часов. Линии датчиков сохраняют приоритет.

RESET очищает выходы и запись. Экспорт ограничен последними 9999 записями GPIO и меткой конца. Через час модельного времени выполните RESET. Пауза останавливает часы, ручное управление остаётся доступным.

## Desktop and browser

Open `esp_lab.html?lang=en` in a browser or run `python esp_lab.py` with Python 3.10+ and Tk. Run the Windows launcher from the extracted directory. The desktop app uses Tk directly. Both panels provide 32 digital output controls, BOOT on GPIO 0, reset, a synthetic ADC slider, blink and NDJSON trace export. In the full workbench choose ESP32-S3 DevKitC-1 and ESP32-S3 · Live. Keep Board controls expanded for the simulated clock to advance. Circuit inputs take priority. Live mode is transient.

This is a behavioral DevKitC-1 model. It has no Xtensa instruction engine, BIN execution, flash transport, radio, electrical validation or physical USB. Download mode models the boot state only. The pin layout is not a SuperMini wiring reference.

Изображается DevKitC-1. Это не распиновка SuperMini. Загрузчик обозначен состоянием. Нет исполнения BIN, эмуляции Xtensa, электрической модели, USB, Wi-Fi или Bluetooth.

## Development

From the repository root, rebuild the standalone panel with `python native/build_esp_web.py`. Run `python native/test_esp_lab.py` with Node.js on PATH to compare model traces using a minimal DOM harness.
