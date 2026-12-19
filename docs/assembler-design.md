# Ассемблер

Ассемблер — опциональный путь. Основной бинарник и встраиваемый рантайм не зависят от `as` или `nasm`.

## Уровень 1 — внешние asm-функции

Нужна новая форма объявления: `extern "asm" fn fast_memcpy(dst: *u8, src: *u8, n: i64) -> *u8`. Это изменение публичного синтаксиса, поэтому без отдельного согласования не делается.

Компиляция:
- LLVM-путь: ассемблировать файл через `cc -c`, передать объектный файл линковщику.
- Нативный путь: встроенный эмиттер не линкует объектные файлы, поэтому уровень 1 останется LLVM-only, либо потребует отдельный загрузчик.

## Уровень 2 — inline asm

`asm! { ... }` с операндами `in`, `out`, `reg`, `mem` и списком клобберов. lowering идёт через LLVM inline assembly. Язык помечает такую function как `unsafe/asm`.

## Уровень 3 — naked-функции

`@naked fn name(...)` без пролога и эпилога. Требует точного соглашения вызова и отдельной проверки для каждого target.

## Что уже можно использовать без новых ключевых слов

- `extern "C" fn ...` через LLVM-бэкенд: обычные нативные функции.
- Встроенный ассемблер x86-64 внутри компилятора: `x64_emitter.hpp`, используется native backend и JIT-подобными путями.
- SIMD-операции пока не объявлены в языке.

## Блокер

Уровни 1–3 требуют изменений синтаксиса и отдельной модели сборки объектов. По правилам проекта продолжаем только после явного подтверждения.


## EasyASM interoperability

The standalone [EasyASM project](https://github.com/fanxcz/easyasm) provides a small x86-64 assembly language and a C API for assembling explicit low-level routines. Its current stable boundary is an external C API / LLVM FFI integration; it does not yet lower N++ AST nodes or implement an `asm {}` language construct. The N++ Native backend continues to use its own `x64_emitter.hpp` until EasyASM supports the same PE/ELF image model, relocations, calling conventions, and target matrix. See the [EasyASM N++ integration contract](https://github.com/fanxcz/easyasm/blob/main/docs/NPP_INTEGRATION.md).
