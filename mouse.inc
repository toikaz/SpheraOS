; ============================================================
;  mouse.inc  -  PS/2 mouse for the SpheraOS GUI
;  Polled (no IRQ12): the GUI reads port 60h/64h itself.
;  Include it in gui.asm inside the code, before the "Variables"
;  block:   %include "mouse.inc"
;  Needs: BITS 16, ORG 0, DS = CS, bbseg = back buffer segment.
; ============================================================

; ---- 8042 keyboard controller helpers -------------------------
kbc_wait_in:                    ; CF=1 on timeout: input buffer still full
    push cx
    mov cx, 0xFFFF
.l:
    in al, 0x64
    test al, 2
    jz .ok
    loop .l
    pop cx
    stc
    ret
.ok:
    pop cx
    clc
    ret

kbc_wait_out:                   ; read one byte from 60h into AL, CF=1 on timeout
    push cx
    push dx
    mov dx, 12                  ; about 0.8 s in total (a mouse reset takes ~0.5 s)
.o:
    mov cx, 0xFFFF
.l:
    in al, 0x64
    test al, 1
    jnz .ok
    loop .l
    dec dx
    jnz .o
    pop dx
    pop cx
    stc
    ret
.ok:
    pop dx
    pop cx
    in al, 0x60
    clc
    ret

aux_send:                       ; BL = byte sent to the mouse
    call kbc_wait_in
    jc .r
    mov al, 0xD4                ; "next byte goes to the second port"
    out 0x64, al
    call kbc_wait_in
    jc .r
    mov al, bl
    out 0x60, al
.r:
    ret

; ---- probe: is there a PS/2 mouse that answers? ----------------
mouse_probe:                    ; CF=0 and mouse_ok=1 when a mouse answers
    mov byte [mouse_ok], 0
    call kbc_wait_in
    jc .no
    mov al, 0xA8                ; enable the mouse port
    out 0x64, al
    mov bl, 0xFF                ; reset the mouse
    call aux_send
    jc .no
    call kbc_wait_out           ; 0xFA = ACK
    jc .no
    cmp al, 0xFA
    jne .no
    call kbc_wait_out           ; 0xAA = self-test passed
    jc .no
    cmp al, 0xAA
    jne .no
    call kbc_wait_out           ; device id 0x00, ignored
    jc .no
    mov bl, 0xF4                ; start sending movement packets
    call aux_send
    jc .no
    call kbc_wait_out           ; ACK
    jc .no
    mov byte [mouse_ok], 1
    clc
    ret
.no:
    stc
    ret

; ---- startup choice (text mode, before the VGA switch) ---------
choose_input:
    mov ax, 0x0003
    int 0x10
    cmp byte [mouse_ok], 0
    je .none
    mov si, s_inmenu
    call tt_print
.key:
    xor ah, ah
    int 0x16
    cmp al, '1'
    je .mouse
    cmp al, '2'
    je .kbd
    jmp .key
.mouse:
    mov byte [use_mouse], 1
    ret
.kbd:
    mov byte [use_mouse], 0
    ret
.none:
    mov byte [use_mouse], 0
    mov si, s_nomouse
    call tt_print
    mov ah, 0x86                ; pause 2 s so the message can be read
    mov cx, 0x001E
    mov dx, 0x8480
    int 0x15
    ret

tt_print:                       ; SI = asciiz, BIOS teletype output
    lodsb
    test al, al
    jz .r
    mov ah, 0x0E
    mov bx, 0x0007
    int 0x10
    jmp tt_print
.r:
    ret

; ---- packet reader: call once per main-loop pass ---------------
mouse_poll:
    cmp byte [mouse_ok], 0
    je .r
.loop:
    in al, 0x64
    mov ah, al
    and ah, 0x21                ; bit 0 = data ready, bit 5 = it is mouse data
    cmp ah, 0x21
    jne .r                      ; nothing from the mouse
    in al, 0x60
    mov bx, [mpk_n]
    test bx, bx
    jnz .have
    test al, 0x08               ; byte 0 of a packet always has bit 3 set
    jz .loop                    ; out of sync: drop the byte
.have:
    mov [mpk + bx], al
    inc bx
    cmp bx, 3
    jb .store
    xor bx, bx
    mov [mpk_n], bx
    call mouse_packet
    jmp .loop
.store:
    mov [mpk_n], bx
    jmp .loop
.r:
    ret

mouse_packet:                   ; three bytes received: move the pointer
    movzx ax, byte [mpk+1]      ; dx
    test byte [mpk], 0x10       ; X sign bit
    jz .px
    sub ax, 256
.px:
    add [mouse_x], ax
    cmp word [mouse_x], 0
    jge .xr
    mov word [mouse_x], 0
.xr:
    cmp word [mouse_x], 319
    jle .yy
    mov word [mouse_x], 319

.yy:
    movzx ax, byte [mpk+2]      ; dy (positive = up on the device)
    test byte [mpk], 0x20       ; Y sign bit
    jz .py
    sub ax, 256
.py:
    neg ax                      ; screen Y grows downward
    add [mouse_y], ax
    cmp word [mouse_y], 0
    jge .yr
    mov word [mouse_y], 0
.yr:
    cmp word [mouse_y], 199
    jle .bt
    mov word [mouse_y], 199

.bt:
    mov al, [mpk]               ; left button: remember the press edge
    and al, 1
    mov bl, [mouse_prev]
    mov [mouse_prev], al
    test al, al
    jz .nb
    test bl, bl
    jnz .nb                     ; still held down: not a new click
    mov byte [mouse_click], 1
.nb:
    mov byte [dirty], 1
    ret

; ---- is the mouse inside window SI?  ZF=1 if not ----------------
mouse_in_win:
    mov ax, [mouse_x]
    sub ax, [si+W_X]
    jl .no
    cmp ax, [si+W_W]
    jge .no
    mov ax, [mouse_y]
    sub ax, [si+W_Y]
    jl .no
    cmp ax, [si+W_H]
    jge .no
    mov ax, 1
    test ax, ax                 ; ZF=0: inside
    ret
.no:
    xor ax, ax                  ; ZF=1: outside
    ret

; ---- left button pressed: act on what is under the pointer -----
mouse_focus:
    cmp byte [paint_on], 0      ; paint mode uses the button itself
    jne .r
    mov word [mhit], 0
    mov si, [focus]
    test si, si
    jz .scan
    call mouse_in_win
    jz .scan
    jmp .got                    ; the focused window is under the pointer
.scan:
    xor bx, bx
.l:
    cmp bx, MAXWIN
    jae .none
    mov si, bx
    shl si, WSHIFT
    add si, wins
    cmp byte [si+W_USED], 0
    je .n
    call mouse_in_win
    jz .n
    mov [mhit], si              ; the last hit is drawn on top
.n:
    inc bx
    jmp .l
.none:
    mov si, [mhit]
    test si, si
    jz .r                       ; click on the desktop
.got:
    mov [focus], si
    mov byte [dirty], 1
    ; close box: rel x in W_W-10..W_W-4, rel y in 2..8
    mov bx, [mouse_x]
    sub bx, [si+W_X]
    mov cx, [si+W_W]
    sub cx, 10
    cmp bx, cx
    jl .notclose
    add cx, 6
    cmp bx, cx
    jg .notclose
    mov dx, [mouse_y]
    sub dx, [si+W_Y]
    cmp dx, 2
    jl .notclose
    cmp dx, 8
    jg .notclose
    call close_focus
    ret
.notclose:
    mov dx, [mouse_y]           ; title bar: start dragging the window
    sub dx, [si+W_Y]
    cmp dx, TITLE_H
    jge .body
    cmp word [si+W_MAX], 0
    jne .body                   ; maximized windows stay put
    mov [drag_win], si
    mov ax, [mouse_x]
    sub ax, [si+W_X]
    mov [drag_dx], ax
    mov ax, [mouse_y]
    sub ax, [si+W_Y]
    mov [drag_dy], ax
    mov byte [drag_on], 1
    ret
.body:
    cmp byte [si+W_TYPE], T_FILES
    jne .r
    call mouse_files
.r:
    ret

; ---- a click in the Files list: select; click again to open ----
mouse_files:                    ; SI = Files window
    mov ax, [mouse_y]
    sub ax, [si+W_Y]
    sub ax, ROW0
    jl .r
    xor dx, dx
    mov cx, ROW_H
    div cx                      ; AX = visible row
    cmp ax, [frows]
    jae .r
    mov bx, ax
    mov ax, [si+W_SEL]          ; first visible entry = W_SEL - (W_SEL mod frows)
    xor dx, dx
    div word [frows]
    mov cx, [si+W_SEL]
    sub cx, dx
    add bx, cx                  ; BX = entry under the pointer
    push si
    push bx
    call dir_count
    pop bx
    pop si
    cmp bx, ax
    jae .r                      ; below the last entry
    cmp bx, [si+W_SEL]
    jne .sel
    call open_sel               ; already selected: open it
    ret
.sel:
    mov [si+W_SEL], bx
.r:
    ret

; ---- window drag: called every pass, follows the held button ----
mouse_drag:
    cmp byte [drag_on], 0
    je .r
    cmp byte [mouse_prev], 0
    je .stop
    mov si, [drag_win]
    cmp byte [si+W_USED], 0
    je .stop
    mov ax, [mouse_x]
    sub ax, [drag_dx]
    jge .x1
    xor ax, ax
.x1:
    mov dx, 320
    sub dx, [si+W_W]
    cmp ax, dx
    jle .x2
    mov ax, dx
.x2:
    mov [si+W_X], ax
    mov ax, [mouse_y]
    sub ax, [drag_dy]
    jge .y1
    xor ax, ax
.y1:
    mov dx, TASKBAR_Y
    sub dx, [si+W_H]
    cmp ax, dx
    jle .y2
    mov ax, dx
.y2:
    mov [si+W_Y], ax
    mov byte [dirty], 1
    ret
.stop:
    mov byte [drag_on], 0
.r:
    ret

; ---- arrow cursor: Windows-style, 12x17, black outline, white fill
; X = black, o = white, . = transparent. Drawn into the back buffer.
draw_cursor:
    cmp byte [use_mouse], 0
    je .r
    mov ax, [bbseg]
    mov es, ax
    xor si, si                  ; row 0..16
.row:
    cmp si, 12
    jae .r
    mov ax, [mouse_y]
    add ax, si
    cmp ax, 200
    jae .rn
    imul ax, ax, 320
    add ax, [mouse_x]
    mov [cur_base], ax
    xor cx, cx                  ; column 0..11
.col:
    cmp cx, 8
    jae .rn
    mov bx, si
    imul bx, bx, 8
    add bx, cx
    mov al, [cur_src+bx]
    cmp al, '.'
    je .cn
    mov ax, [mouse_x]
    add ax, cx
    cmp ax, 320
    jae .cn
    mov di, [cur_base]
    add di, cx
    mov dl, 15                  ; white
    cmp al, 'X'
    jne .put
    mov dl, 0                   ; black outline
.put:
    mov [es:di], dl
.cn:
    inc cx
    jmp .col
.rn:
    inc si
    jmp .row
.r:
    ret

; ---- data ------------------------------------------------------
use_mouse   db 0                ; 1 = mouse + keyboard, 0 = keyboard only
mouse_ok    db 0                ; 1 = a PS/2 mouse answered the probe
mouse_prev  db 0                ; left button of the previous packet
mouse_click db 0                ; set by mouse_poll, cleared by the main loop
mouse_x     dw 160
mouse_y     dw 100
mpk         db 0, 0, 0          ; packet bytes
mpk_n       dw 0                ; bytes of the packet received so far
cur_base    dw 0
mhit        dw 0                ; window under the pointer
drag_on     db 0
drag_win    dw 0
drag_dx     dw 0
drag_dy     dw 0
cur_src:
    db "X......."
    db "XX......"
    db "XoX....."
    db "XooX...."
    db "XoooX..."
    db "XooooX.."
    db "XoooooX."
    db "XooooXX."
    db "XooXoX.."
    db "XoXXooX."
    db "XX..XoX."
    db "X...XX.."
s_inmenu    db 13,10,"PS/2 mouse found.",13,10,"  1 - mouse + keyboard",13,10,"  2 - keyboard only",13,10,"> ",0
s_nomouse   db 13,10,"No PS/2 mouse - keyboard control.",13,10,0
