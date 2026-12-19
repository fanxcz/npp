# Golden contract for compiler, interpreter and VM.
# OUT entries are lines; the runner joins them with newlines.
# BACKENDS lists the code generators that must produce the same result.

set(GOLDEN_CASES
    wrap
    width_ops
    div_zero_const
    defer_order
    arg_order
    f64_fmt
    strings
    struct_copy
    slice_read
    array_oob_const
    pointer_out
    generics
    match_enum
    scalar_match
)

set(GOLDEN_wrap_BACKENDS "native;llvm")
set(GOLDEN_wrap_EXIT 0)
set(GOLDEN_wrap_OUT "-9223372036854775808")

set(GOLDEN_div_zero_const_MODE check)
set(GOLDEN_div_zero_const_DIAG "NX2001")

set(GOLDEN_defer_order_BACKENDS "native;llvm")
set(GOLDEN_defer_order_EXIT 0)
set(GOLDEN_defer_order_OUT "body;two;one")

set(GOLDEN_arg_order_BACKENDS "native;llvm")
set(GOLDEN_arg_order_EXIT 0)
set(GOLDEN_arg_order_OUT "1;2;3")

set(GOLDEN_f64_fmt_BACKENDS "native;llvm")
set(GOLDEN_f64_fmt_EXIT 0)
set(GOLDEN_f64_fmt_OUT "1e+15;0.3;1.5")

set(GOLDEN_strings_BACKENDS "native;llvm")
set(GOLDEN_strings_EXIT 0)
set(GOLDEN_strings_OUT "12;6;ab;bc")

set(GOLDEN_struct_copy_BACKENDS "native;llvm")
set(GOLDEN_struct_copy_EXIT 0)
set(GOLDEN_struct_copy_OUT "1;9")

set(GOLDEN_slice_read_BACKENDS "native;llvm")
set(GOLDEN_slice_read_EXIT 0)
set(GOLDEN_slice_read_OUT "2;20;30")

set(GOLDEN_array_oob_const_MODE check)
set(GOLDEN_array_oob_const_DIAG "NX2001")

set(GOLDEN_pointer_out_BACKENDS "native;llvm")
set(GOLDEN_pointer_out_EXIT 0)
set(GOLDEN_pointer_out_OUT "42")

set(GOLDEN_generics_BACKENDS "llvm")
set(GOLDEN_generics_EXIT 0)
set(GOLDEN_generics_OUT "7;npp")

set(GOLDEN_match_enum_BACKENDS "native;llvm")
set(GOLDEN_match_enum_EXIT 0)
set(GOLDEN_match_enum_OUT "3")

set(GOLDEN_scalar_match_BACKENDS "native;llvm")
set(GOLDEN_scalar_match_EXIT 0)
set(GOLDEN_scalar_match_OUT "10;20;0;1;0")

set(GOLDEN_width_ops_BACKENDS "native;llvm")
set(GOLDEN_width_ops_EXIT 0)
set(GOLDEN_width_ops_OUT "-128;1;32767;4294967294;255;-32768;true;5")
