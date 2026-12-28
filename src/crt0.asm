; SPDX-License-Identifier: GPL-3.0-only
; AMDesk OS .COM program startup. Loaded at PSP:0100, DS=ES=SS=PSP.
        cpu 8086
        bits 16
%ifndef EXE
        global  _start
%endif
        global  _int21
        global  _int10
        global  _int16
        global  _int13
        global  _int25
        global  _int26
        global  _int33
        global  _int19_
        global  __U4D
        global  __U4M
        global  __I4D
        global  __I4M
        extern  main_
        group   DGROUP CONST CONST2 _DATA _BSS
        segment _TEXT class=CODE
%ifndef EXE
_start:
        cld
        mov     ax, cs
        mov     ds, ax
        mov     es, ax
        call    main_
        mov     ah, 0x4c
        int     0x21
.hang:  jmp     .hang
%endif

; generic interrupt caller: intXX(Regs *r), Regs {ax,bx,cx,dx,si,di,bp,ds,es,flags}
%macro INTCALLER 2
%1:
        push    bp
        mov     bp, sp
        push    bx
        push    si
        push    di
        push    ds
        push    es
        mov     bx, [bp+4]
        mov     [cs:.ptr], bx
        mov     ax, [bx+0]
        push    word [bx+18]
        push    word [bx+16]
        push    word [bx+14]
        push    word [bx+12]
        push    word [bx+10]
        push    word [bx+8]
        push    word [bx+6]
        push    word [bx+4]
        push    word [bx+2]
        push    ax
        pop     ax
        pop     bx
        pop     cx
        pop     dx
        pop     si
        pop     di
        pop     bp
        pop     ds
        pop     es
        popf
        int     %2
        sti
        pushf
        push    es
        push    ds
        push    bp
        push    di
        push    si
        push    dx
        push    cx
        push    bx
        push    ax
        mov     bp, sp
        mov     ax, cs
        mov     ds, ax
        mov     bx, [cs:.ptr]
        pop     ax
        mov     [bx+0], ax
        pop     ax
        mov     [bx+2], ax
        pop     ax
        mov     [bx+4], ax
        pop     ax
        mov     [bx+6], ax
        pop     ax
        mov     [bx+8], ax
        pop     ax
        mov     [bx+10], ax
        pop     ax
        mov     [bx+12], ax
        pop     ax
        mov     [bx+14], ax
        pop     ax
        mov     [bx+16], ax
        pop     ax
        mov     [bx+18], ax
        pop     es
        pop     ds
        pop     di
        pop     si
        pop     bx
        pop     bp
        ret
.ptr    dw 0
%endmacro
        INTCALLER _int21, 0x21
        INTCALLER _int10, 0x10
        INTCALLER _int16, 0x16
        INTCALLER _int13, 0x13
        INTCALLER _int33, 0x33
        INTCALLER _int19_, 0x19
; INT 25/26 leave flags on stack
%macro ABSINT 2
%1:
        push    bp
        mov     bp, sp
        push    bx
        push    si
        push    di
        push    ds
        push    es
        mov     bx, [bp+4]
        mov     [cs:.ptr], bx
        mov     ax, [bx+0]
        push    word [bx+18]
        push    word [bx+16]
        push    word [bx+14]
        push    word [bx+12]
        push    word [bx+10]
        push    word [bx+8]
        push    word [bx+6]
        push    word [bx+4]
        push    word [bx+2]
        push    ax
        pop     ax
        pop     bx
        pop     cx
        pop     dx
        pop     si
        pop     di
        pop     bp
        pop     ds
        pop     es
        popf
        int     %2
        pop     ax              ; flags left by DOS
        push    ax
        push    es
        push    ds
        push    bp
        push    di
        push    si
        push    dx
        push    cx
        push    bx
        push    ax
        mov     bp, sp
        mov     ax, cs
        mov     ds, ax
        mov     bx, [cs:.ptr]
        pop     ax
        mov     [bx+0], ax
        pop     ax
        mov     [bx+2], ax
        pop     ax
        mov     [bx+4], ax
        pop     ax
        mov     [bx+6], ax
        pop     ax
        mov     [bx+8], ax
        pop     ax
        mov     [bx+10], ax
        pop     ax
        mov     [bx+12], ax
        pop     ax
        mov     [bx+14], ax
        pop     ax
        mov     [bx+16], ax
        pop     ax
        mov     [bx+18], ax
        pop     es
        pop     ds
        pop     di
        pop     si
        pop     bx
        pop     bp
        ret
.ptr    dw 0
%endmacro
        ABSINT _int25, 0x25
        ABSINT _int26, 0x26

__U4M:
        push    bx
        push    cx
        push    si
        push    di
        mov     si, ax
        mov     di, dx
        mov     ax, si
        mul     bx
        push    ax
        push    dx
        mov     ax, si
        mul     cx
        mov     si, ax
        mov     ax, di
        mul     bx
        add     si, ax
        pop     dx
        pop     ax
        add     dx, si
        pop     di
        pop     si
        pop     cx
        pop     bx
        ret
__U4D:
        push    si
        push    di
        push    bp
        xor     si, si
        xor     di, di
        mov     bp, 32
.loop:
        shl     ax, 1
        rcl     dx, 1
        rcl     di, 1
        rcl     si, 1
        cmp     si, cx
        ja      .sub
        jb      .nosub
        cmp     di, bx
        jb      .nosub
.sub:
        sub     di, bx
        sbb     si, cx
        inc     ax
.nosub:
        dec     bp
        jnz     .loop
        mov     cx, si
        mov     bx, di
        pop     bp
        pop     di
        pop     si
        ret
__I4M:
        jmp     __U4M
__I4D:
        push    si
        xor     si, si
        test    dx, dx
        jns     .pos1
        not     dx
        neg     ax
        sbb     dx, -1
        inc     si
.pos1:
        test    cx, cx
        jns     .pos2
        not     cx
        neg     bx
        sbb     cx, -1
        xor     si, 1
.pos2:
        call    __U4D
        test    si, si
        jz      .done
        not     dx
        neg     ax
        sbb     dx, -1
.done:
        pop     si
        ret
        segment ZZPAD class=CODE align=16
        segment CONST class=DATA align=16
        segment CONST2 class=DATA
        segment _DATA class=DATA
        segment _BSS class=BSS
