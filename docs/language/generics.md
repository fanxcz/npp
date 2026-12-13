# Generic functions (MVP)

N++ supports a deliberately small form of generics: type parameters on
**functions**, resolved by inference at each call and compiled by
monomorphization. This MVP has no traits, impl blocks, generic enums, or
generic structs.

## Syntax

~~~npp
fn identity<T>(value: T) -> T {
    return value
}

fn main() -> i64 {
    let number = identity(42)          // T = i64
    let text = identity("hello")       // T = string
    print(number)
    print(text)
    return 0
}
~~~

A type parameter name is in scope in the parameter list, the return type, and
the function body. Type parameter names must not be repeated.

## Inference rules

- For a parameter whose type is exactly `T`, the argument's type is bound to
  `T`. Literal arguments use their contextual type (`42` → `i64`, `1.5` →
  `f64`, `"x"` → `string`).
- For `[]T`, `[T; N]`, and `*T` parameters, `T` is bound from the argument's
  element or pointee type when that shape is known.
- All type parameters must be inferred from the call arguments. A call that
  cannot infer one is an `NX2001` error. Explicit type arguments are not
  supported yet.
- Every call is rewritten to a concrete specialization whose name is derived
  from the template name and the inferred types, for example
  `identity__i64`. Templates themselves are never emitted.

## Backend support

The LLVM backend supports generic templates end to end. The builtin native
backend rejects any program containing a template declaration with `NX3001`,
even though the emitted specializations would be ordinary functions; use
`npp check <file> --backend native` to detect this before building.

## Current limitations

- No generic enums or structs, so `Result<T, E>` and `Option<T>` remain
  concrete helper enums for now.
- No trait bounds, no explicit instantiation syntax, and no recursion through
  a type parameter's own operations beyond what the concrete specialization
  supports.
- Inference uses local binding types and literal types; a call whose argument
  type requires full interprocedural analysis is not inferred.
