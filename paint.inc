; ============================================================
;  paint.inc  -  wallpaper painter for the SpheraOS GUI
;  Canvas 40 x 25 cells, each cell = 8 x 8 pixels on the 320x200
;  screen. Saved as WALL.DAT (1000 bytes, one color index per cell).
;  Include in gui.asm before the "Strings" block:  %include "paint.inc"
;
;  F9       paint mode on / off (Esc also leaves it)
;  Arrows   move the cell cursor
;  Space    paint the cell          +/-    next / previous color
;  PgUp/Dn  color +-16              Ctrl+F fill the whole canvas
;  Ctrl+S   save WALL.DAT
;  Mouse    hold the left button to paint (when the mouse is on)
; ============================================================

WALL_W    equ 40
WALL_H    equ 25
WALL_N    equ 1000

; ---- toggle paint mode -----------------------------------------
paint_toggle:
    xor byte [paint_on], 1
    mov word [msgp], 0
    cmp byte [paint_on], 0
    je .r
    mov word [msgp], s_paint_on
.r:
    mov byte [dirty], 1
    ret

; ---- keys while painting: AH = scan, AL = ascii ----------------
paint_key:
    cmp ah, 0x01                ; Esc: leave
    je paint_toggle

    cmp ah, 0x48                ; Up
    jne .dn
    cmp word [pcy], 0
    je .redraw
    dec word [pcy]
    jmp .redraw
.dn:
    cmp ah, 0x50                ; Down
    jne .lf
    cmp word [pcy], WALL_H-1
    jae .redraw
    inc word [pcy]
    jmp .redraw
.lf:
    cmp ah, 0x4B                ; Left
    jne .rt
    cmp word [pcx], 0
    je .redraw
    dec word [pcx]
    jmp .redraw
.rt:
    cmp ah, 0x4D                ; Right
    jne .pu
    cmp word [pcx], WALL_W-1
    jae .redraw
    inc word [pcx]
    jmp .redraw
.pu:
    cmp ah, 0x49                ; PgUp
    jne .pd
    add byte [pcol], 16
    jmp .redraw
.pd:
    cmp ah, 0x51                ; PgDn
    jne .ch
    sub byte [pcol], 16
    jmp .redraw

.ch:
    cmp al, ' '                 ; Space: paint
    je .paint
    cmp al, 13                  ; Enter: paint
    je .paint
    cmp al, '+'
    jne .mi
    inc byte [pcol]
    jmp .redraw
.mi:
    cmp al, '-'
    jne .sv
    dec byte [pcol]
    jmp .redraw
.sv:
    cmp al, 0x13                ; Ctrl+S: save
    jne .fl
    call save_wall
    jmp .redraw
.fl:
    cmp al, 0x06                ; Ctrl+F: fill everything with pcol
    jne .redraw
    push es
    mov ax, cs
    mov es, ax
    mov al, [pcol]
    mov di, wall_cv
    mov cx, WALL_N
    rep stosb
    pop es
    jmp .redraw
.paint:
    call paint_cell
.redraw:
    mov byte [dirty], 1
    ret

; ---- mouse painting: called each pass while the button is held --
paint_at_mouse:
    mov ax, [mouse_x]
    shr ax, 3
    mov [pcx], ax
    mov ax, [mouse_y]
    shr ax, 3
    mov [pcy], ax
    call paint_cell
    mov byte [dirty], 1
    ret

; ---- set the cell (pcx, pcy) to the current color --------------
paint_cell:
    mov ax, [pcy]
    imul ax, ax, WALL_W
    add ax, [pcx]
    mov bx, ax
    mov al, [pcol]
    mov [wall_cv+bx], al
    ret

; ---- draw the canvas into the back buffer (ES = bbseg) ---------
draw_wall:
    mov ax, [bbseg]
    mov es, ax
    xor dx, dx                  ; DX = screen row 0..199
.row:
    mov ax, dx
    shr ax, 3                   ; cell row
    mov bx, ax
    imul bx, bx, WALL_W
    add bx, wall_cv             ; BX -> cells of this cell row
    mov ax, dx
    imul ax, ax, 320
    mov di, ax
    xor si, si                  ; cell column 0..39
.cell:
    mov al, [bx+si]
    mov cx, 8
    rep stosb                   ; 8 pixels of this cell
    inc si
    cmp si, WALL_W
    jb .cell
    inc dx
    cmp dx, 200
    jb .row
    ret

; ---- the whole paint screen (redraw calls this when paint_on) --
paint_frame:
    call draw_wall
    ; status bar
    mov al, 0
    xor bx, bx
    mov cx, 184
    mov dx, 320
    mov si, 16
    call fill_rect
    mov si, s_paint
    mov bx, 4
    mov cx, 186
    mov dl, 15
    call draw_str
    mov si, [msgp]
    test si, si
    jz .nomsg
    mov bx, 140
    mov cx, 186
    mov dl, 14
    call draw_str
.nomsg:
    ; current color swatch
    mov al, [pcol]
    mov bx, 300
    mov cx, 186
    mov dx, 16
    mov si, 12
    call fill_rect
    ; cursor cell: 1-pixel frame around the cell
    mov bx, [pcx]
    shl bx, 3
    mov cx, [pcy]
    shl cx, 3
    mov [pfx], bx
    mov [pfy], cx
    mov al, 15
    mov dx, 8
    mov si, 1
    call fill_rect              ; top
    mov bx, [pfx]
    mov cx, [pfy]
    add cx, 7
    mov al, 15
    mov dx, 8
    mov si, 1
    call fill_rect              ; bottom
    mov bx, [pfx]
    mov cx, [pfy]
    mov al, 15
    mov dx, 1
    mov si, 8
    call fill_rect              ; left
    mov bx, [pfx]
    add bx, 7
    mov cx, [pfy]
    mov al, 15
    mov dx, 1
    mov si, 8
    call fill_rect              ; right
    call draw_cursor            ; mouse pointer on top
    call blit
    ret

; ---- load / save WALL.DAT -------------------------------------
load_wall:
    mov si, wall_name
    call find_name
    jc .fill
    mov ax, [di+26]
    mov [lf_clu], ax
    mov word [lf_size], WALL_N
    mov ax, cs
    mov [dseg], ax
    mov word [doff], wall_cv
    mov word [dlimit], wall_cv+WALL_N
    call load_chain
    jc .fill
    cmp word [got], WALL_N
    jne .fill
    ret
.fill:                          ; no file yet: plain canvas in the old color
    push es
    mov ax, cs
    mov es, ax
    mov al, [cfg]
    mov di, wall_cv
    mov cx, WALL_N
    rep stosb
    pop es
    ret

save_wall:
    mov si, wall_name
    mov di, wall_cv
    mov cx, WALL_N
    call fs_write
    jc .bad
    mov word [msgp], s_wsaved
    ret
.bad:
    mov word [msgp], s_nowrite
    ret

; ---- data ------------------------------------------------------
paint_on  db 0
pcol      db 15                 ; current color index
pcx       dw 0
pcy       dw 0
pfx       dw 0
pfy       dw 0
wall_name db "WALL    DAT"
s_paint   db "PAINT ^S save F9 exit", 0
s_paint_on db "PAINT: Space=paint +/-=color", 0
s_wsaved  db "Wallpaper saved", 0
wall_cv   times WALL_N db 0
