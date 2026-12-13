# Type Specialization

N++ is statically typed. Every expression type is known before execution, so profiling argument types at runtime would duplicate information already available statically.

Specialization already exists in the frontend: `SemanticAnalyzer` monomorphizes generic functions, and `Program` contains only concrete versions such as `identity__i64`. The VM and JIT receive ready-to-run code without a type check at each call.

Remaining work:

- Inline caches at call sites: the `FuncInfo` address is cached by instruction index. Implemented in the VM.
- JIT versions for stable patterns: `fn add(a: i64, b: i64) -> i64 { a + b }` is compiled with Cranelift. Other functions remain in the VM.
- Polymorphism across two or three types is represented through enum payloads rather than dynamic dispatch. Monomorphic branches cannot be inferred from a signature when the payload has multiple variants; JIT guards for this case remain separate work.

Differential tests in `tests/golden/` compare specialized versions (JIT and monomorphized generics) with the general implementations (tree and VM). Results must match in stdout, exit code, and diagnostic code.
