; ============================================================
;  ASCII.BIN - ASCII / CP437 code table viewer for SpheraOS
;
;  Build:  nasm -f bin ascii.asm -o ASCII.BIN
;  Run:    run /BIN/ASCII.BIN
;
;  Shows codes 0..255, 4 per line. Any key = next page,
;  ESC = exit.
; ============================================================
BITS 16
ORG 0

start:
    pusha
    push ds
    push es
    push cs
    pop ds
    push cs
    pop es

    mov si, title
    call puts
    call nl

    xor bx, bx                  ; BX = current code
.page:
    mov cx, 20                  ; rows per page
.row:
    mov bp, 4                   ; columns per row
.col:
    cmp bx, 256
    jae .done
    call print_entry
    inc bx
    dec bp
    jnz .col
    call nl
    dec cx
    jnz .row

    mov si, more
    call puts
    call getkey
    cmp al, 27
    je .done
    jmp .page

.done:
    call nl
    pop es
    pop ds
    popa
    retf

; BX = code
print_entry:
    mov al, bl
    call print_hex8
    mov al, ' '
    call putc
    mov ax, bx
    call print_dec3
    mov al, ' '
    call putc
    mov al, bl
    cmp bl, 32
    jb .dot
    cmp bl, 127
    je .dot
    jmp .out
.dot:
    mov al, '.'
.out:
    call putc
    mov al, ' '
    call putc
    mov al, ' '
    call putc
    ret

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

getkey:
    mov ah, 4
    int 0x80
    ret

print_hex8:
    push ax
    shr al, 4
    call .nib
    pop ax
    and al, 0x0F
    call .nib
    ret
.nib:
    add al, '0'
    cmp al, '9'
    jbe .out
    add al, 7
.out:
    jmp putc

print_dec3:
    pusha
    mov cx, 100
    xor dx, dx
    div cx
    add al, '0'
    call putc
    mov ax, dx
    mov cl, 10
    xor dx, dx
    div cl
    add al, '0'
    call putc
    mov al, ah
    add al, '0'
    call putc
    popa
    ret

title   db "ASCII / CP437 table 0..255  (any key = next page, ESC = exit)", 10, 0
more    db "-- more --", 0
