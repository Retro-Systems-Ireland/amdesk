; SPDX-License-Identifier: GPL-3.0-only
; Copyright (C) 2026 Steve O'Doherty - Retro Systems Ireland
; Friendly non-boot disk sector for AMDesk OS setup disk 2+.
        cpu 8086
        bits 16
        org 0x7c00
        jmp short start
        nop
        times 59 db 0
start:
        cli
        xor ax, ax
        mov ds, ax
        mov ss, ax
        mov sp, 0x7c00
        sti
        mov si, msg
.print:
        lodsb
        test al, al
        jz .key
        mov ah, 0x0e
        mov bx, 0x0007
        int 0x10
        jmp .print
.key:
        xor ah, ah
        int 0x16
        int 0x19
msg db 13,10,"This is AMDesk Setup Disk 2, not a boot disk.",13,10
    db "Remove it and reboot from drive C:, or insert Setup Disk 1.",13,10
    db "To finish an existing install: boot from C:, exit the",13,10
    db "desktop to DOS, select this disk in the Gotek, then",13,10
    db "run A:\COMPLETE.  Press a key to reboot.",13,10,0
        times 510-($-$$) db 0
        dw 0xaa55
