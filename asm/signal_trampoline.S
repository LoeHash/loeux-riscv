.section .text.__signal_trampoline_
.globl __signal_trampoline_
__signal_trampoline_:
    li a7, 22
    ecall
    