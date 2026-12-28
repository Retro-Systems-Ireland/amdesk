; SPDX-License-Identifier: GPL-3.0-only
; AMDesk OS .EXE startup (small model, DS=DGROUP).
        cpu 8086
        bits 16
        global  _start
        extern  main_
        group   DGROUP CONST CONST2 _DATA _BSS STACK
        segment _TEXT class=CODE
_start:
        mov     ax, DGROUP
        mov     ds, ax
        mov     es, ax
        cld
        call    main_
        mov     ah, 0x4c
        int     0x21
.hang:  jmp     .hang
        segment CONST class=DATA align=16
        segment CONST2 class=DATA
        segment _DATA class=DATA
        segment _BSS class=BSS
        segment STACK class=STACK
        resb    2048
