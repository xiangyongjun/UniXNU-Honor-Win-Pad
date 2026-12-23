// ARM64 Image, one page of code followed by the FD and the diagnostic FAT.
.text
.global _start
_start:
    b enter
    nop
    .quad 0
    .quad 0x2701000
    .quad 0xa
    .quad 0,0,0
    .ascii "ARM\x64"
    .word 0
enter:
    adr x4, _start
    mov x5, #0x2700000
    add x6, x5, #4096
    add x6, x4, x6
    mov x7, #0xaa100000
    cmp x6, x7
    b.ls safe
    mov x8, #0xad600000
    cmp x4, x8
    b.lo stop
safe:
    mov x12, #0xfc800000
    add x12, x12, #180, lsl #12
    mov w13, #0xff00
    bl stripe
    add x4, x4, #4096
    mov x5, x7
    mov x6, #0x100000
    bl copy
    // Restore the erased FD tail before entering SEC.
    mov x6, #0x200000
    mov x9, #-1
fill:
    stp x9,x9,[x5],#16
    subs x6,x6,#16
    b.ne fill
    mov x5, #0xab000000
    mov x6, #0x2600000
    bl copy
    mov w13, #0xffff
    bl stripe
    dsb sy
    ic iallu
    mov w13, #0xffff
    bl stripe
    dsb sy
    isb
    br x7
stripe:
    mov x15, #0x10000
    add x14, x15, #0x2000
paint:
    stp w13,w13,[x12],#8
    subs x14,x14,#8
    b.ne paint
    dsb sy
    ret
copy:
    ldp x9,x10,[x4],#16
    stp x9,x10,[x5],#16
    subs x6,x6,#16
    b.ne copy
    ret
stop:
    wfe
    b stop
.balign 4096,0
