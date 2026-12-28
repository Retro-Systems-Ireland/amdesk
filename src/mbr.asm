; SPDX-License-Identifier: GPL-3.0-only
; Copyright (C) 2026 Steve O'Doherty - Retro Systems Ireland
; AMDesk OS master boot record: loads active partition VBR to 7C00h.
        cpu 8086
        bits 16
        org 0x7c00
start:
        cli
        xor ax, ax
        mov ds, ax
        mov es, ax
        mov ss, ax
        mov sp, 0x7c00
        sti
        cld
        mov [drive], dl
        ; relocate self to 0600h
        mov si, 0x7c00
        mov di, 0x0600
        mov cx, 256
        rep movsw
        jmp 0x0000:0x0600 + (relocated - start)
relocated:
        mov si, 0x0600 + (msg_boot - start)
.print:
        lodsb
        test al, al
        jz .scan0
        mov ah, 0x0e
        mov bx, 0x0007
        int 0x10
        jmp .print
.scan0:
        mov bx, 0x0600 + 446
        mov cx, 4
.scan:
        cmp byte [bx], 0x80
        je .found
        add bx, 16
        loop .scan
        mov si, 0x0600 + (msg_nopart - start)
        jmp fail
.found:
        mov dh, [bx+1]
        mov cx, [bx+2]
        mov dl, [0x0600 + (drive - start)]
        mov ax, 0x0201
        mov bx, 0x7c00
        int 0x13
        jc .err
        cmp word [0x7dfe], 0xaa55
        jne .err
        mov dl, [0x0600 + (drive - start)]
        jmp 0x0000:0x7c00
.err:
        mov si, 0x0600 + (msg_err - start)
fail:
        lodsb
        test al, al
        jz .key
        mov ah, 0x0e
        mov bx, 0x0007
        int 0x10
        jmp fail
.key:
        xor ah, ah
        int 0x16
        int 0x19
msg_boot   db "AMDesk MBR", 13, 10, 0
msg_nopart db "AMDesk OS: no active partition. Press a key to reboot.", 13, 10, 0
msg_err    db "AMDesk OS: cannot load boot sector. Press a key to reboot.", 13, 10, 0
drive      db 0
        times 446-($-$$) db 0
        times 64 db 0
        dw 0xaa55
