; SPDX-License-Identifier: GPL-3.0-only
; Amstrad PC1640 mouse button hook (INT 6 from keyboard firmware).
; AL bit0: 0=M1(left) 1=M2(right); AL bit7: 0=press 1=release.
; Return carry clear = no key token inserted.
        cpu 8086
        bits 16
        global  _amstrad_mouse_install
        global  _amstrad_mouse_remove
        global  _am_btn_state
        group   DGROUP CONST CONST2 _DATA _BSS
        segment _TEXT class=CODE
_amstrad_mouse_install:
        push    es
        xor     ax, ax
        mov     es, ax
        mov     ax, [es:0x18]
        mov     [cs:old_off], ax
        mov     ax, [es:0x1a]
        mov     [cs:old_seg], ax
        cli
        mov     word [es:0x18], int6_handler
        mov     [es:0x1a], cs
        sti
        pop     es
        ret
_amstrad_mouse_remove:
        push    es
        xor     ax, ax
        mov     es, ax
        cli
        mov     ax, [cs:old_off]
        mov     [es:0x18], ax
        mov     ax, [cs:old_seg]
        mov     [es:old_seg2], ax
        mov     ax, [cs:old_seg]
        mov     [es:0x1a], ax
        sti
        pop     es
        ret
int6_handler:
        push    ax
        push    bx
        push    ds
        mov     bx, cs
        mov     ds, bx
        mov     bl, al
        and     bl, 1
        test    al, 0x80
        jnz     .release
        ; press: set bit
        mov     al, 1
        cmp     bl, 0
        je      .set
        mov     al, 2
.set:   or      [_am_btn_state], al
        jmp     .done
.release:
        mov     al, 0xfe
        cmp     bl, 0
        je      .clear
        mov     al, 0xfd
.clear: and     [_am_btn_state], al
.done:
        pop     ds
        pop     bx
        pop     ax
        clc
        iret
old_off dw 0
old_seg dw 0
old_seg2 dw 0
        segment CONST class=DATA align=16
        segment CONST2 class=DATA
        segment _DATA class=DATA
_am_btn_state db 0
        segment _BSS class=BSS
