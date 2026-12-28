; SPDX-License-Identifier: GPL-3.0-only
; Copyright (C) 2026 Steve O'Doherty - Retro Systems Ireland
; AMDesk OS 1.0 kernel entry, interrupt stubs and low-level helpers.
; 8086 code only.
        cpu 8086
        bits 16

        global  _start
        global  _bios_int
        global  _exec_jump
        global  _terminate_to_kernel
        global  _kernel_ss
        global  _kernel_sp
        global  _boot_drive
        global  _kernel_ds
        global  _dgroup_para
        global  __U4D
        global  __U4M
        global  __I4D
        global  __I4M
        extern  _kmain
        extern  _int21_dispatch
        extern  _int25_dispatch
        extern  _int26_dispatch

        group   DGROUP CONST CONST2 _DATA _BSS

        segment _TEXT class=CODE
_start:
        cli
        mov     ax, cs
        mov     ds, ax
        mov     es, ax
        mov     [cs:_kernel_ds], ax
        mov     ax, cs
        mov     ss, ax
        mov     sp, 0xfffe
        sti
        cld
        mov     [cs:_boot_drive], dl
        ; install interrupt vectors
        xor     ax, ax
        mov     es, ax
        mov     word [es:0x20*4], int20_handler
        mov     [es:0x20*4+2], cs
        mov     word [es:0x21*4], int21_handler
        mov     [es:0x21*4+2], cs
        mov     word [es:0x25*4], int25_handler
        mov     [es:0x25*4+2], cs
        mov     word [es:0x26*4], int26_handler
        mov     [es:0x26*4+2], cs
        mov     word [es:0x27*4], int27_handler
        mov     [es:0x27*4+2], cs
        mov     ax, ds
        mov     es, ax
        call    _kmain
.hang:
        cli
        hlt
        jmp     .hang

; struct Regs { u16 ax,bx,cx,dx,si,di,bp,ds,es,flags; }  (offsets 0..18)
; int21 handler: build Regs on stack, call C dispatcher, restore.

; Copy Regs frame between program stack (SS:BP) and kernel buffer.
; Input: BP=frame offset on stack. Uses _frame_depth slot.
; copy_frame_in: stack -> buffer, returns DI=buffer offset (kernel DS)
copy_frame_in:
        push    si
        push    cx
        mov     al, [cs:_frame_depth]
        inc     al
        and     al, 3
        mov     [cs:_frame_depth], al
        xor     ah, ah
        mov     di, ax
        mov     cl, 4
        shl     di, cl
        mov     cl, 2
        shl     ax, cl
        add     di, ax
        add     di, _frame_bufs
        mov     si, bp
        mov     cx, 10
.in_loop:
        mov     ax, [ss:si]
        mov     [di], ax
        add     si, 2
        add     di, 2
        loop    .in_loop
        sub     di, 20
        pop     cx
        pop     si
        ret
; copy_frame_out: buffer (DI) -> stack frame (SS:BP), decrement depth
copy_frame_out:
        push    si
        push    cx
        mov     si, bp
        mov     cx, 10
.out_loop:
        mov     ax, [di]
        mov     [ss:si], ax
        add     si, 2
        add     di, 2
        loop    .out_loop
        mov     al, [cs:_frame_depth]
        dec     al
        and     al, 3
        mov     [cs:_frame_depth], al
        pop     cx
        pop     si
        ret

int21_handler:
        pushf
        push    ds
        push    es
        push    bp
        push    di
        push    si
        push    dx
        push    cx
        push    bx
        push    ax
        ; memory layout from SP: ax bx cx dx si di bp es ds flags -- but C
        ; struct wants ds before es; swap the two slots.
        mov     bp, sp
        push    ds
        mov     ax, [bp+14]
        mov     dx, [bp+16]
        mov     [bp+14], dx
        mov     [bp+16], ax
        pop     ds
        mov     ax, cs
        mov     ds, ax
        call    copy_frame_in
        ; switch to per-depth kernel stack (2000+depth*100 : 0ffe)
        push    di
        push    bp
        mov     al, [cs:_frame_depth]
        xor     ah, ah
        mov     bx, ax
        add     bx, bx
        mov     ax, ss
        mov     [cs:_saved_ss+bx], ax
        mov     ax, sp
        mov     [cs:_saved_sp+bx], ax
        mov     al, [cs:_frame_depth]
        xor     ah, ah
        mov     cl, 11
        shl     ax, cl
        mov     bx, 0xe800
        sub     bx, ax
        mov     ax, cs
        cli
        mov     ss, ax
        mov     sp, bx
        sti
        push    di
        call    _int21_dispatch
        pop     di
        mov     al, [cs:_frame_depth]
        xor     ah, ah
        mov     bx, ax
        add     bx, bx
        cli
        mov     ax, [cs:_saved_ss+bx]
        mov     ss, ax
        mov     sp, [cs:_saved_sp+bx]
        sti
        pop     bp
        pop     di
        call    copy_frame_out
        ; restore ds/es from (possibly modified) frame: offsets ds=14 es=16
        mov     bp, sp
        mov     ax, [bp+14]
        mov     dx, [bp+16]
        mov     [bp+14], dx
        mov     [bp+16], ax
        pop     ax
        pop     bx
        pop     cx
        pop     dx
        pop     si
        pop     di
        pop     bp
        pop     es
        pop     ds
        ; stack: modified flags, ip, cs, original flags
        push    ax
        push    bp
        mov     bp, sp
        mov     ax, [bp+10]
        and     ax, ~0x08d5
        mov     [bp+10], ax
        mov     ax, [bp+4]
        and     ax, 0x08d5
        or      [bp+10], ax
        pop     bp
        pop     ax
        add     sp, 2
        iret

int25_handler:
        pushf
        push    ds
        push    es
        push    bp
        push    di
        push    si
        push    dx
        push    cx
        push    bx
        push    ax
        mov     bp, sp
        push    ds
        mov     ax, [bp+14]
        mov     dx, [bp+16]
        mov     [bp+14], dx
        mov     [bp+16], ax
        pop     ds
        mov     ax, cs
        mov     ds, ax
        call    copy_frame_in
        ; switch to per-depth kernel stack (2000+depth*100 : 0ffe)
        push    di
        push    bp
        mov     al, [cs:_frame_depth]
        xor     ah, ah
        mov     bx, ax
        add     bx, bx
        mov     ax, ss
        mov     [cs:_saved_ss+bx], ax
        mov     ax, sp
        mov     [cs:_saved_sp+bx], ax
        mov     al, [cs:_frame_depth]
        xor     ah, ah
        mov     cl, 11
        shl     ax, cl
        mov     bx, 0xe800
        sub     bx, ax
        mov     ax, cs
        cli
        mov     ss, ax
        mov     sp, bx
        sti
        push    di
        call    _int25_dispatch
        pop     di
        mov     al, [cs:_frame_depth]
        xor     ah, ah
        mov     bx, ax
        add     bx, bx
        cli
        mov     ax, [cs:_saved_ss+bx]
        mov     ss, ax
        mov     sp, [cs:_saved_sp+bx]
        sti
        pop     bp
        pop     di
        call    copy_frame_out
        mov     bp, sp
        mov     ax, [bp+14]
        mov     dx, [bp+16]
        mov     [bp+14], dx
        mov     [bp+16], ax
        pop     ax
        pop     bx
        pop     cx
        pop     dx
        pop     si
        pop     di
        pop     bp
        pop     es
        pop     ds
        ; stack: modified flags, ip, cs, original flags
        push    ax
        push    bp
        mov     bp, sp
        mov     ax, [bp+10]
        and     ax, ~0x08d5
        mov     [bp+10], ax
        mov     ax, [bp+4]
        and     ax, 0x08d5
        or      [bp+10], ax
        pop     bp
        pop     ax
        add     sp, 2
        ; stack now: ip, cs, merged flags (DOS leaves flags for caller)
        retf

int26_handler:
        pushf
        push    ds
        push    es
        push    bp
        push    di
        push    si
        push    dx
        push    cx
        push    bx
        push    ax
        mov     bp, sp
        push    ds
        mov     ax, [bp+14]
        mov     dx, [bp+16]
        mov     [bp+14], dx
        mov     [bp+16], ax
        pop     ds
        mov     ax, cs
        mov     ds, ax
        call    copy_frame_in
        ; switch to per-depth kernel stack (2000+depth*100 : 0ffe)
        push    di
        push    bp
        mov     al, [cs:_frame_depth]
        xor     ah, ah
        mov     bx, ax
        add     bx, bx
        mov     ax, ss
        mov     [cs:_saved_ss+bx], ax
        mov     ax, sp
        mov     [cs:_saved_sp+bx], ax
        mov     al, [cs:_frame_depth]
        xor     ah, ah
        mov     cl, 11
        shl     ax, cl
        mov     bx, 0xe800
        sub     bx, ax
        mov     ax, cs
        cli
        mov     ss, ax
        mov     sp, bx
        sti
        push    di
        call    _int26_dispatch
        pop     di
        mov     al, [cs:_frame_depth]
        xor     ah, ah
        mov     bx, ax
        add     bx, bx
        cli
        mov     ax, [cs:_saved_ss+bx]
        mov     ss, ax
        mov     sp, [cs:_saved_sp+bx]
        sti
        pop     bp
        pop     di
        call    copy_frame_out
        mov     bp, sp
        mov     ax, [bp+14]
        mov     dx, [bp+16]
        mov     [bp+14], dx
        mov     [bp+16], ax
        pop     ax
        pop     bx
        pop     cx
        pop     dx
        pop     si
        pop     di
        pop     bp
        pop     es
        pop     ds
        ; stack: modified flags, ip, cs, original flags
        push    ax
        push    bp
        mov     bp, sp
        mov     ax, [bp+10]
        and     ax, ~0x08d5
        mov     [bp+10], ax
        mov     ax, [bp+4]
        and     ax, 0x08d5
        or      [bp+10], ax
        pop     bp
        pop     ax
        add     sp, 2
        ; stack now: ip, cs, merged flags (DOS leaves flags for caller)
        retf

; INT 20h / INT 27h: terminate current program (AH=31 style for 27h handled in C
; via int21; here plain terminate with code 0).
int20_handler:
        mov     ax, 0x4c00
        int     0x21
        iret
int27_handler:
        mov     ax, 0x3100
        mov     dx, 0x1000
        int     0x21
        iret

; void _cdecl bios_int(int n, Regs *r)
_bios_int:
        push    bp
        mov     bp, sp
        push    bx
        push    si
        push    di
        push    ds
        push    es
        mov     bx, [bp+6]      ; regs ptr (near, kernel DS)
        mov     [cs:.regsptr], bx
        mov     byte [cs:.intnum], 0
        mov     ax, [bp+4]
        mov     [cs:.intnum], al
        mov     ax, [bx+0]
        push    word [bx+18]    ; flags
        push    word [bx+16]    ; es
        push    word [bx+14]    ; ds
        push    word [bx+12]    ; bp
        push    word [bx+10]    ; di
        push    word [bx+8]     ; si
        push    word [bx+6]     ; dx
        push    word [bx+4]     ; cx
        push    word [bx+2]     ; bx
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
        db      0xcd            ; INT imm8
.intnum db      0
        sti                     ; popf above loaded caller flags (often 0):
                                ; never leave interrupts masked, or the
                                ; BIOS timer tick (40:6C) freezes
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
        ; recover regs pointer from saved stack frame: it was in [bp_orig+6];
        ; we saved it in a static instead:
        mov     bx, [cs:.regsptr]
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
.regsptr dw     0

; void _cdecl exec_jump(u16 psp, u16 cs_, u16 ip, u16 ss_, u16 sp_, u16 ax_)
; Saves kernel SS:SP, switches to program, far jumps. Never returns here;
; termination goes through _terminate_to_kernel.
_exec_jump:
        push    bp
        push    bx
        push    si
        push    di
        mov     bp, sp
        add     bp, 6
        mov     ax, ss
        mov     [cs:_kernel_ss], ax
        mov     ax, sp
        mov     [cs:_kernel_sp], ax
        mov     ax, [bp+4]      ; psp
        mov     ds, ax
        mov     es, ax
        mov     bx, [bp+6]      ; cs
        mov     cx, [bp+8]      ; ip
        mov     dx, [bp+10]     ; ss
        mov     si, [bp+12]     ; sp
        mov     ax, [bp+14]     ; ax for program
        cli
        mov     ss, dx
        mov     sp, si
        sti
        push    bx
        push    cx
        xor     bx, bx
        xor     cx, cx
        xor     dx, dx
        xor     si, si
        xor     di, di
        xor     bp, bp
        retf

; Called from C termination path (kernel DS restored by int21 stub).
; Restores kernel stack saved by exec_jump and returns into exec caller:
; the saved SP points at exec_jump's frame; we pop bp and ret.
_terminate_to_kernel:
        cli
        mov     ax, [cs:_kernel_ss]
        mov     ss, ax
        mov     sp, [cs:_kernel_sp]
        sti
        mov     ax, cs
        mov     ds, ax
        mov     es, ax
        pop     di
        pop     si
        pop     bx
        pop     bp
        ret

_dgroup_para dw 0x5a5a    ; patched by build script from linker map

; ---- 32-bit helpers (Watcom convention) ----
; __U4M: DX:AX * CX:BX -> DX:AX
__U4M:
        push    bx
        push    cx
        push    si
        push    di
        mov     si, ax
        mov     di, dx
        mov     ax, si
        mul     bx              ; low*low -> DX:AX
        push    ax
        push    dx
        mov     ax, si
        mul     cx              ; low*high
        mov     si, ax
        mov     ax, di
        mul     bx              ; high*low
        add     si, ax
        pop     dx
        pop     ax
        add     dx, si
        pop     di
        pop     si
        pop     cx
        pop     bx
        ret

; __U4D: DX:AX / CX:BX -> DX:AX quotient, CX:BX remainder
__U4D:
        push    si
        push    di
        push    bp
        xor     si, si          ; remainder high
        xor     di, di          ; remainder low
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

; __I4M: signed multiply (low 32 bits same as unsigned)
__I4M:
        jmp     __U4M

; __I4D: signed divide DX:AX / CX:BX -> DX:AX, remainder CX:BX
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
_kernel_ss      dw 0
_kernel_sp      dw 0
_boot_drive     db 0
                db 0
_kernel_ds      dw 0
_frame_depth    db 0
                db 0
_frame_bufs     times 80 db 0
_saved_ss       dw 0,0,0,0
_saved_sp       dw 0,0,0,0
        segment _BSS class=BSS
