# Shared list of deterministic programs used by native/LLVM backend parity
# tests. Programs here must:
#   - compile with both backends,
#   - exit with code 0,
#   - print deterministic output (no stdin, clock, randomness or host files).

set(PARITY_PROGRAMS
    arith
    calls
    loops
    for_ranges
    wide_frame
    print_types
    strings_full
    string_edges
    short_circuit
    statement_lines
    bitwise
    arrays
    structs
    enums
    slices
    f64
    fixed_width
    math_phys
    defer
    lists
    json
    json_builtins
    crypto
    crypto_builtins
    option_result
    toi64_smoke
    match_ranges
    mutable_slice
)
