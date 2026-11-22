; ============================================================
;  WC.BIN - count lines, words and bytes in a file
;
;  Build:  nasm -f bin wc.asm -o WC.BIN
;  Run:    run /BIN/WC.BIN
;
;  Reads a file name from the user, loads it through the kernel
;  API and prints:  lines words bytes file
; ============================================================
BITS 16
ORG 0

BUFFER  equ 0x1000
MAXBUF  equ 0xE000

start:
    pusha
    push ds
    push es
    push cs
    pop ds
    push cs
    pop es

    mov si, banner
    call puts

.main:
    mov si, prompt
    call puts
    mov di, pathbuf
    mov cx, 63
    xor al, al
    mov ah, 3
    int 0x80
    jc .done
    cmp byte [pathbuf], 0
    je .done

    mov si, pathbuf
    mov di, BUFFER
    mov cx, MAXBUF
    mov ah, 6
    int 0x80
    jc .err
    mov [size], ax

    xor bx, bx                  ; byte index
    xor cx, cx                  ; lines
    xor dx, dx                  ; words
    xor bp, bp                  ; inside a word?
.loop:
    cmp bx, [size]
    jae .counted
    mov al, [BUFFER+bx]
    inc bx
    cmp al, 10
    jne .noword
    inc cx
.noword:
    cmp al, ' '
    je .space
    cmp al, 9
    je .space
    cmp al, 13
    je .space
    cmp al, 10
    je .space
    test bp, bp
    jnz .next
    inc dx
    mov bp, 1
    jmp .next
.space:
    xor bp, bp
.next:
    jmp .loop

.counted:
    mov ax, cx
    call print_udec
    mov al, ' '
    call putc
    mov ax, dx
    call print_udec
    mov al, ' '
    call putc
    mov ax, [size]
    call print_udec
    mov si, bytes_lbl
    call puts
    mov si, pathbuf
    call puts
    call nl
    jmp .main

.err:
    mov si, err_read
    call puts
    jmp .main

.done:
    pop es
    pop ds
    popa
    retf

puts:
    mov ah, 1
    int 0x80
    ret

putc:
    mov ah, 2
    int 0x80
    ret

nl:
    mov al, 10
    jmp putc

print_udec:
    pusha
    mov bx, 10
    xor cx, cx
    test ax, ax
    jnz .loop
    mov al, '0'
    call putc
    jmp .done
.loop:
    xor dx, dx
    div bx
    push dx
    inc cx
    test ax, ax
    jnz .loop
.out:
    pop ax
    add al, '0'
    call putc
    loop .out
.done:
    popa
    ret

banner      db "SpheraOS wc - count lines, words and bytes. Empty line = exit.", 10, 0
prompt      db "file> ", 0
bytes_lbl   db " bytes  ", 0
err_read    db "cannot read file", 10, 0

size        dw 0
pathbuf     times 64 db 0

; The read buffer starts at offset 0x1000, so keep code/data below it.
times 0x1000-($-$$) db 0
