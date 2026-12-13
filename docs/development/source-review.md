# Source review

Use the root `.clang-format` for C and C++ and the compiler formatter for N++ sources. Preserve public names and ABI contracts when refactoring. Prefer descriptive local names, explicit units, checked conversions and error handling. Keep mechanical formatting separate from behavioral changes.

Before merging, build the host compiler and run CTest. For embedded changes, run the ESP-IDF firmware matrix for ESP32, S2, S3 and C3. A successful cross-build does not establish hardware functionality. Verify serial startup, GPIO and peripheral behavior on a spare board before flashing a production device.

Record the exact commands and results in the pull request. Preserve license notices and accurate contribution history.
