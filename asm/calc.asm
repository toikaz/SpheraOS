; ============================================================
;  CALC.BIN - integer expression calculator for SpheraOS
;
;  Build:  nasm -f bin calc.asm -o CALC.BIN
;  Run:    run /BIN/CALC.BIN
;
;  Supports 16-bit signed integers, + - * / %, parentheses,
;  unary +/- and hexadecimal input (0x1F or $1F).
;  Empty line or a line starting with 'q' exits.
; ============================================================
BITS 16
ORG 0

MAXLINE equ 128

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
    mov di, linebuf
    mov cx, MAXLINE-1
    xor al, al
    mov ah, 3
    int 0x80
    jc .done

    mov word [parse_ptr], linebuf
    call skipsp
    cmp byte [si], 0
    je .done
    mov al, [si]
    or al, 0x20
    cmp al, 'q'
    je .done

    mov byte [errflag], 0
    mov word [errmsg], err_syntax
    call expr
    mov [acc], ax

    call skipsp
    cmp byte [errflag], 0
    jne .error
    cmp byte [si], 0
    jne .syntax

    mov si, res_eq
    call puts
    mov ax, [acc]
    call print_sdec
    call nl
    jmp .main

.syntax:
    mov si, err_syntax
    call puts
    jmp .main
.error:
    mov si, [errmsg]
    call puts
    jmp .main

.done:
    pop es
    pop ds
    popa
    retf

; ------------------------------------------------------------
;  Recursive descent parser
; ------------------------------------------------------------
expr:
    call term
    push ax
.loop:
    call skipsp
    mov al, [si]
    cmp al, '+'
    je .add
    cmp al, '-'
    je .sub
    pop ax
    ret
.add:
    inc word [parse_ptr]
    call term
    pop bx
    add bx, ax
    push bx
    jmp .loop
.sub:
    inc word [parse_ptr]
    call term
    pop bx
    sub bx, ax
    push bx
    jmp .loop

term:
    call factor
    push ax
.loop:
    call skipsp
    mov al, [si]
    cmp al, '*'
    je .mul
    cmp al, '/'
    je .div
    cmp al, '%'
    je .mod
    pop ax
    ret
.mul:
    inc word [parse_ptr]
    call factor
    pop bx
    imul bx
    push ax
    jmp .loop
.div:
    inc word [parse_ptr]
    call factor
    pop bx
    test ax, ax
    jz .zero
    mov cx, ax
    mov ax, bx
    cwd
    idiv cx
    push ax
    jmp .loop
.mod:
    inc word [parse_ptr]
    call factor
    pop bx
    test ax, ax
    jz .zero
    mov cx, ax
    mov ax, bx
    cwd
    idiv cx
    push dx
    jmp .loop
.zero:
    cmp byte [errflag], 0
    jne .zerr
    mov word [errmsg], err_div
.zerr:
    call parse_error
    xor ax, ax
    ret

factor:
    call skipsp
    mov al, [si]
    cmp al, '+'
    je .plus
    cmp al, '-'
    je .minus
    jmp primary
.plus:
    inc word [parse_ptr]
    jmp factor
.minus:
    inc word [parse_ptr]
    call factor
    neg ax
    ret

primary:
    call skipsp
    mov si, [parse_ptr]
    mov al, [si]
    cmp al, '('
    je .paren
    cmp al, '$'
    je .hex
    cmp al, '0'
    jne .digit
    mov al, [si+1]
    or al, 0x20
    cmp al, 'x'
    je .hex0x
.digit:
    mov al, [si]
    cmp al, '0'
    jb .bad
    cmp al, '9'
    ja .bad
    xor bx, bx
.dec_loop:
    mov al, [si]
    cmp al, '0'
    jb .dec_done
    cmp al, '9'
    ja .dec_done
    sub al, '0'
    xor ah, ah
    mov cx, ax
    mov ax, bx
    mov dx, 10
    mul dx
    add ax, cx
    mov bx, ax
    inc si
    jmp .dec_loop
.dec_done:
    mov [parse_ptr], si
    mov ax, bx
    ret
.hex0x:
    add si, 2
    jmp .hex_start
.hex:
    inc si
.hex_start:
    mov di, si
    xor bx, bx
.hex_loop:
    mov al, [si]
    call hexval
    jc .hex_done
    mov cl, al
    xor ch, ch
    mov ax, bx
    mov dx, 16
    mul dx
    add ax, cx
    mov bx, ax
    inc si
    jmp .hex_loop
.hex_done:
    cmp si, di
    je .bad
    mov [parse_ptr], si
    mov ax, bx
    ret
.paren:
    inc word [parse_ptr]
    call expr
    call skipsp
    cmp byte [si], ')'
    jne .bad
    inc word [parse_ptr]
    ret
.bad:
    call parse_error
    xor ax, ax
    ret

parse_error:
    mov byte [errflag], 1
    mov si, linebuf
.find:
    cmp byte [si], 0
    je .end
    inc si
    jmp .find
.end:
    mov [parse_ptr], si
    ret

skipsp:
    mov si, [parse_ptr]
.l:
    mov al, [si]
    cmp al, ' '
    je .s
    cmp al, 9
    je .s
    mov [parse_ptr], si
    ret
.s:
    inc si
    jmp .l

hexval:
    cmp al, '0'
    jb .no
    cmp al, '9'
    jbe .dig
    or al, 0x20
    cmp al, 'a'
    jb .no
    cmp al, 'f'
    ja .no
    sub al, 'a'-10
    clc
    ret
.dig:
    sub al, '0'
    clc
    ret
.no:
    stc
    ret

; ------------------------------------------------------------
;  Output helpers
; ------------------------------------------------------------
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

print_sdec:
    test ax, ax
    jns .pos
    push ax
    mov al, '-'
    call putc
    pop ax
    neg ax
.pos:
    call print_udec
    ret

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

; ------------------------------------------------------------
;  Data
; ------------------------------------------------------------
banner      db "SpheraOS calculator. Type an expression, 'q' to quit.", 10
            db "  + - * / %  ( )  decimal, 0xNN or $NN hex", 10, 0
prompt      db "calc> ", 0
res_eq      db " = ", 0
err_syntax  db "syntax error", 10, 0
err_div     db "division by zero", 10, 0

acc         dw 0
parse_ptr   dw 0
errflag     db 0
errmsg      dw err_syntax
linebuf     times MAXLINE db 0
