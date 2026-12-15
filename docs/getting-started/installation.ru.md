# Установка N++ и Studio

## Готовые сборки N++ 4.0 (после публикации)
Предыдущий стабильный релиз: [3.0.0](https://github.com/fanxcz/nplusplus/releases/tag/v3.0.0). Предварительный: [3.1.0-rc.2](https://github.com/fanxcz/nplusplus/releases/tag/v3.1.0-rc.2). Текущая версия исходников — 4.0.0-dev.1. Ищите соответствующий тег после успешного CI; до этого используйте предыдущий опубликованный пакет или сборку исходников. Проверяйте Releases и Actions.

Windows x64: скачайте установщик npp-setup-*-windows-x86_64.exe и его .sha256, сравните хеш Get-FileHash -Algorithm SHA256, затем запустите EXE. Откройте новый PowerShell: npp --version, npp doctor, npp self-test. Portable-вариант: распакуйте ZIP в новую папку и добавьте bin в PATH.

Linux x86-64/macOS ARM64: скачайте архив и его .sha256. Для Linux:

~~~bash
sha256sum -c npp-linux-x86_64.tar.gz.sha256
mkdir -p "$HOME/.local/npp-preview"
tar -xzf npp-linux-x86_64.tar.gz -C "$HOME/.local/npp-preview"
export PATH="$HOME/.local/npp-preview/bin:$PATH"
npp --version
npp doctor
npp self-test
~~~

На macOS используйте npp-macos-arm64.tar.gz и shasum -a 256 -c. При несовместимой GLIBC соберите из исходников, не заменяйте системную библиотеку. Не смешивайте файлы версий. Studio поставляется отдельным архивом из успешной сборки Studio desktop; Windows — START.bat/Studio.exe, Linux/macOS — START.sh при наличии Python/Tk.

## Первый проект
Создайте hello.npp:

~~~npp
fn main() {
    print("Hello, N++")
}
~~~

Выполните npp check hello.npp и npp run hello.npp.

## Сборка исходников
Нужны Git, CMake 3.20+, C++20-компилятор, Python 3.11+ для embedded-инструментов. На Windows используйте Developer PowerShell for Visual Studio. Для LLVM и SDL см. [Installation](installation.md).

~~~bash
git clone https://github.com/fanxcz/nplusplus.git
cd nplusplus
git checkout main
cmake -S . -B build -DNPP_BUILD_TESTS=ON
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
~~~

Для multi-config Visual Studio добавьте --config Release к build и -C Release к ctest. Бинарник находится в build или build/Release. Studio: START.bat либо python studio/studio.py. Не игнорируйте ошибки CI.

## ESP32-S3
Новый SDK использует ESP-IDF 5.5.2, не Arduino. Установите и активируйте ESP-IDF (https://docs.espressif.com/projects/esp-idf/en/v5.5.2/esp32s3/get-started/). Задайте абсолютные NPP_COMPILER и NPP_SDK_ROOT. Проверьте npp embedded boards. Сначала соберите пример, затем сделайте полную проверенную копию Flash перед любой записью. [Native SDK](../../native/README.md) · [Studio](../../studio/README.md) · [Pult](https://github.com/fanxcz/pultesp32s3).
