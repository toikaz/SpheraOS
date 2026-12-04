; asm/panic.asm -> asm/panic.bin -> /SYS/PANIC.BIN
; Deliberately divides by zero to test the kernel panic handler.
BITS 16
ORG 0

start:
    mov ax, 1
    xor bx, bx
    div bx                      ; #DE: divide error, vector 0
    retf