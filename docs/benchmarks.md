# Benchmarks

The figures below were measured locally on Windows x64 with Clang 23.1.3, using the same `npp` executable. Measurements include process startup, which understates the VM's relative advantage.

| Mode | 200,000 loop iterations |
|---|---|
| tree-walking (`--interp=tree`) | 193 ms |
| stack-based VM (`--vm`) | 57 ms |

Ratio: approximately 3.4× in favor of the VM. Source: `tests/vm_bench.npp`.

Not measured:

- The JIT currently compiles only `fn add(a: i64, b: i64) -> i64 { a + b }`; there are not enough samples for a reliable comparison with the VM.
- The native backend is not included because it compiles programs rather than interpreting them.
- SDL graphics and input have not been benchmarked.

To reproduce: build the project, then measure `npp run tests/vm_bench.npp --interp=tree` and `npp run tests/vm_bench.npp --vm`.
