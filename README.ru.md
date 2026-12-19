# N++ 4.0.0-dev.2

[English](README.md) · [Установка](docs/getting-started/installation.ru.md) · [Релизы](https://github.com/fanxcz/npp/releases) · [Справочник](docs/README.md)

N++ — язык со статической типизацией, компилятором на C++20 и редактором Studio. В [прошивке Pult](https://github.com/fanxcz/pultesp32s3/blob/main/firmware/native/main/controller.npp) код на N++ проверяет команды и формирует отчёты USB HID.

Версия 4.0 предварительная. Для стабильной установки доступна [3.0.0](https://github.com/fanxcz/npp/releases/tag/v3.0.0). Перед распаковкой сверьте SHA-256 скачанного архива.

## Первый запуск

Добавьте каталог `bin` установленного компилятора в PATH. Сохраните пример в `sum.npp`.

```npp
fn main() {
    let count: u8 = 255
    print(count + 2)
}
```

```sh
npp check sum.npp
npp run sum.npp --vm
```

Сложение в типе `u8` даёт остаток по модулю 256. Программа напечатает `1`. [Регрессионный тест](tests/golden/width_ops.npp) охватывает также сдвиги и сравнения.

## Studio

![Запуск теста в Studio через виртуальную машину](docs/assets/studio.png)

Откройте проект, выберите файл и нажмите F5. В [руководстве](studio/README.md) описаны точки останова, Git, монитор порта и восстановление прошивки. Строка команд запускает отдельный процесс для каждой команды. Интерактивным программам нужен отдельный терминал.

## Архитектура и сборка

Интерпретатор выполняет проверенное дерево программы напрямую. Виртуальная машина получает байткод. Встроенный генератор поддерживает часть языка на Windows и Linux x86-64. Для LLVM нужен Clang. Сборка CLI для macOS рассчитана на Apple Silicon.

Загрузчик в ОЗУ ESP32-S3 экспериментальный. Постоянная прошивка Pult использует ESP-IDF. Для проверки USB и радио нужна физическая плата.

Для сборки нужны CMake, Ninja, компилятор C++20 и Python 3. Установите Clang для тестов LLVM.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DNPP_BUILD_TESTS=ON
cmake --build build --parallel
ctest --test-dir build --parallel 3 --output-on-failure
```

[Архитектура](docs/architecture.md) · [Поддержка платформ](docs/backend-support-matrix.md) · [SDK](native/README.md) · [Изменения](CHANGELOG.md)

Проект поддерживает [fanxcz](https://github.com/fanxcz). [Лицензия MIT](LICENSE).
