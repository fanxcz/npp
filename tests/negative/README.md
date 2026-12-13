# Negative compiler tests

**Author and maintainer:** [fanxcz](https://github.com/fanxcz)

tests/negative/run.cmake drives the real npp check command against malformed source, integer and array-length overflow, an import cycle, and invalid file inputs.

Each fixture must fail with compiler diagnostic exit status 2 and a stable diagnostic substring. A crash or accepted invalid input fails the test.

Run after a normal build:

~~~sh
ctest --test-dir build -R npp_negative_tests --output-on-failure
~~~

When a diagnostic intentionally changes, update the expected text alongside the compiler change and release notes. Do not turn a crash or a missing diagnostic into an accepted negative-test result.
