# N++ self-hosting work

**Author and maintainer:** [fanxcz](https://github.com/fanxcz)

The selfhost/ directory contains compiler components written in N++ itself. The C++ compiler under src/ remains the reference implementation. The components in this directory are partial and must not be described as a complete self-hosting compiler.

## Components in this directory

| Component | Source | Current scope |
|---|---|---|
| Lexer | lexer_lib.npp | Tokenizes the language token set and reports lexical errors |
| Lexer tests | lexer_test.npp | Checks keywords, literals, operators, comments, escapes, and invalid input |
| Lexer smoke test | lex_self.npp | Runs the N++ lexer over selected N++ source files |
| Parser subset | parser_lib.npp | Recursive-descent parser for a limited declaration, statement, and expression subset |
| Parser tests | parser_test.npp | Focused tests for the parser subset and diagnostics |
| Type-checker subset | typecheck_lib.npp | Basic symbol/type checks for constructs represented by the self-hosted parser |
| Code generator subset | codegen_lib.npp | Emits LLVM IR for a small subset of expressions, statements, and function calls |

These pieces are educational and development scaffolding. Their feature coverage is smaller than the C++ front end, semantic analyzer, and backends.

## Run the self-hosted lexer tests

The LLVM path is used by the current lexer test setup:

~~~sh
npp run selfhost/lexer_test.npp --backend llvm
npp run selfhost/lex_self.npp --backend llvm
~~~

The compiler must be able to locate a compatible clang++ driver. Set NPP_CXX when it is not on PATH.

The lexer smoke example intentionally avoids feeding its own source file containing invalid-input test strings to the normal tokenization smoke path.

## Current limitations

- The parser, type checker, and code generator do not cover the complete N++ language.
- Generic runtime containers and a growable Vec type are not supplied by these partial components.
- Character handling in the self-hosted lexer is byte-oriented and uses string byte helpers.
- The self-hosted compiler does not yet rebuild the full C++ compiler.
- Matching a lexer token stream is not sufficient proof of end-to-end compiler parity.

## Development rule

A self-hosted stage should be promoted only after its accepted and rejected inputs are compared with the reference C++ implementation over the same deterministic corpus. Preserve a minimal regression fixture for each discovered mismatch.
