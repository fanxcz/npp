.section .entry,"ax"
.global _start
.align 4
.Lstack: .word _stack_top
_start:
    l32r a1, .Lstack
    movi a0, 0
    call0 npp_fw_run
.Lhalt:
    j .Lhalt
