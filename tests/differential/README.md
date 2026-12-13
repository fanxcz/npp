# Interpreter and compiled-backend parity tests

**Author and maintainer:** [fanxcz](https://github.com/fanxcz)

The repository has separate parity checks for interpreted execution and compiled output. These suites answer different questions and should not be described as one universal differential test.

## Tree interpreter versus VM

tests/interpreter_vm_parity.cmake runs the focused fixture tests/vm_operators.npp through the tree interpreter and the bytecode VM, then compares exit status and normalized stdout. The fixture covers numeric operators, f64 values held in variables, boolean and string comparisons, logical short-circuiting, range loops, collection loops, and Unicode string iteration.

~~~sh
ctest --test-dir build -R npp_interpreter_vm_parity --output-on-failure
~~~

The compiler also registers separate tree-interpreter and VM golden tests. See tests/interp_golden.cmake, tests/vm_golden.cmake, and tests/golden/cases.cmake.

## Built-in native versus LLVM

tests/differential/run.cmake builds each deterministic program listed in tests/parity_programs.cmake using the native and LLVM backends, runs both executables, and compares exit status and normalized stdout.

The runner requires an x86-64 Windows or Linux host with the built-in emitter and a compatible clang++ driver for the LLVM path. CTest registers it only when the platform and toolchain conditions are met.

~~~sh
cmake -S . -B build -G Ninja -DNPP_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build -R 'npp_(backend_parity|differential_smoke)' --output-on-failure
~~~

## Fixture requirements

Parity fixtures should be deterministic: no stdin, network, current time, random values, graphics/audio devices, or host-specific resource paths unless a test explicitly controls those inputs.

A feature intentionally unavailable in a backend belongs in a backend-specific capability test rather than a parity fixture that assumes it must compile everywhere.

A parity test passing proves only the behavior exercised by its fixture and toolchain. It is not evidence that every program or every platform has identical behavior.
