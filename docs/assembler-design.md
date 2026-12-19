# Ассемблер и низкоуровневый код

Ассемблер — отдельный, явно включаемый низкоуровневый инструмент. Основной компилятор N++ не должен зависеть от NASM, GNU as или EasyASM, если пользователь не выбрал соответствующий путь.

## Текущее состояние N++

- Встроенный x86-64 encoder находится в src/compiler/backend/native/x64_emitter.hpp.
- Native backend формирует CodeImage, метки и rel32 fixups, затем записывает PE32+ для Windows или ELF64 для Linux.
- LLVM backend поддерживает обычный C ABI FFI через extern "C" на проверенных конфигурациях.
- Native backend явно не поддерживает extern.
- Стабильного синтаксиса asm! { ... }, @naked или импорта .asm-файлов пока нет.
- Пример examples/ffi.npp демонстрирует C ABI, а не inline assembly.

## EasyASM

[EasyASM](https://github.com/fanxcz/easyasm) — отдельный лёгкий ассемблер x86-64 на C17. Он предназначен для понятного ручного написания машинно-низкоуровневого кода, учебных примеров и отдельного C API.

См.:
- [Руководство по интеграции](assembler-integration.md)
- [EasyASM: язык и синтаксис](https://github.com/fanxcz/easyasm/blob/main/docs/LANGUAGE.md)
- [EasyASM: кодирование x86-64](https://github.com/fanxcz/easyasm/blob/main/docs/ENCODING.md)
- [EasyASM: примеры](https://github.com/fanxcz/easyasm/tree/main/examples)

EasyASM пока не является backend N++ и не может напрямую компилировать .npp или встраиваться в Native CodeImage. Текущий интерфейс — отдельная C API и самостоятельная сборка. Не заявлять прямую интеграцию до появления проверенного adapter, relocation model и ABI tests.

## Уровни будущей интеграции

### Уровень 1 — внешние asm-функции

Потребуются декларации символов, объектный формат, линковка и проверка ABI. Начальный вариант может быть LLVM-only. Синтаксис extern "asm" fn требует отдельной спецификации и тестов.

### Уровень 2 — inline asm

Потребуется typed AST node с явными inputs, outputs, register clobbers, memory clobber, stack effects и target ABI. Нельзя выводить clobbers из текста эвристически.

### Уровень 3 — naked-функции

Требуют точных соглашений вызова, ручного контроля пролога/эпилога, unwind-политики и отдельных тестов для Windows x64 и System V AMD64.

## Почему нельзя заменять Native emitter прямо сейчас

N++ Native backend выпускает как Windows PE32+, так и Linux ELF64 и использует свой CodeImage/fixup pipeline. EasyASM на текущем этапе создаёт минимальный Linux ELF и имеет другой интерфейс. Замена до реализации совместимого image writer, relocation model, ABI и тестов сломает поддерживаемые N++ targets.

## Критерии готовности

- Единый ABI-контракт и владение буферами.
- Локальные и внешние relocations.
- Проверка System V AMD64 и Microsoft x64 ABI.
- Сравнение байтов с NASM для каждой поддерживаемой формы.
- Исполняемые smoke tests на Linux и Windows.
- Проверка Native/LLVM parity там, где семантика совпадает.
- Явные отрицательные тесты для неподдерживаемых форм.
- Обычная сборка N++ работает, даже если EasyASM отсутствует.

Подробная схема, ABI-таблица и security-модель находятся в [assembler-integration.md](assembler-integration.md).
