# Front-end libFuzzer targets

**Author and maintainer:** [fanxcz](https://github.com/fanxcz)

This directory contains independent libFuzzer entry points for the N++ lexer and parser. The lexer target exercises tokenization; the parser target tokenizes arbitrary bytes and parses the resulting token stream. Malformed input should produce an ordinary diagnostic. A crash, sanitizer finding, or timeout is a defect.

## Requirements and build

Use Clang with compiler-rt/libFuzzer support. GCC and MSVC are not supported by these targets. Fuzz targets are opt-in so normal builds do not change:

~~~sh
cmake -S . -B build-fuzz -G Ninja \
  -DCMAKE_C_COMPILER=clang \
  -DCMAKE_CXX_COMPILER=clang++ \
  -DNPP_BUILD_TESTS=ON \
  -DNPP_BUILD_LIBFUZZER=ON
cmake --build build-fuzz --target npp_fuzz_lexer npp_fuzz_parser
ctest --test-dir build-fuzz --output-on-failure
~~~

## Run longer campaigns

~~~sh
./build-fuzz/npp_fuzz_lexer -max_len=4096 -max_total_time=60 tests/fuzz/corpus/lexer
./build-fuzz/npp_fuzz_parser -max_len=4096 -max_total_time=60 tests/fuzz/corpus/parser
~~~

Use separate writable corpus/output directories for longer runs so checked-in seed files remain unchanged. Preserve every crashing input as a regression seed after minimizing and reviewing it.

## Scope and limits

The harness targets lexer and parser, not semantic analysis, code generation, or runtime. The deterministic npp_frontend_fuzz_smoke CTest remains available in normal test builds. Fuzzing is not a proof of safety; run longer campaigns under sanitizers and report reproducible security-impacting failures privately.
