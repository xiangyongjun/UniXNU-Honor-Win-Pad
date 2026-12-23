// Minimal Darwin ARM64 PID 1 diagnostic. Ask the kernel for our PID, then sleep.
.text
.p2align 2
.globl _start
_start:
    mov x16, #20
    svc #0x80
wait_signal:
    mov x0, #0
    mov x16, #111
    svc #0x80
    b wait_signal
