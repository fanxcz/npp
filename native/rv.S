.section .entry,"ax"
.global _start
.align 2
_start:
    .option push
    .option norelax
    la sp, _stack_top
    .option pop
    call npp_fw_run
1:  j 1b
