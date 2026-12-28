; SPDX-License-Identifier: GPL-3.0-only
; Copyright (C) 2026 Steve O'Doherty - Retro Systems Ireland
; AMDesk OS boot sector. -DFAT16 for hard-disk VBR, else FAT12 floppy.
; Finds AMDESK.SYS, loads it at 0700:0000. Geometry from BPB.
; 16-bit LBA: supports disks/partitions within first 33 MB (30 MB CF OK).
        cpu 8086
        bits 16
        org 0x7c00
KERNEL_SEG equ 0x1000
ROOT_SEG   equ 0x1800
FAT_SEG    equ 0x3000
        jmp short start
        nop
oem_name        db "AMDESK  "
bytes_per_sector dw 512
sectors_per_cluster db 2
reserved_sectors dw 1
fat_count       db 2
root_entries    dw 112
total_sectors16 dw 1440
media_byte      db 0xf9
sectors_per_fat dw 3
sectors_per_track dw 9
heads           dw 2
hidden_sectors  dd 0
total_sectors32 dd 0
drive_number    db 0
reserved_byte   db 0
boot_signature  db 0x29
volume_id       dd 0x20261226
volume_label    db "AMDESK     "
%ifdef FAT16
fs_type         db "FAT16   "
%else
fs_type         db "FAT12   "
%endif
start:
        cli
        xor ax, ax
        mov ds, ax
        mov ss, ax
        mov sp, 0x7c00
        sti
        cld
        mov [drive_number], dl
        mov ax, [sectors_per_fat]
        xor bx, bx
        mov bl, [fat_count]
        mul bx
        add ax, [reserved_sectors]
        add ax, [hidden_sectors]
        mov [root_lba], ax
        mov ax, [root_entries]
        mov cl, 4
        shr ax, cl
        mov cx, ax
        add ax, [root_lba]
        mov [data_lba], ax
        mov ax, [root_lba]
        mov bx, ROOT_SEG
        call load_secs
        jc disk_err
        mov ax, ROOT_SEG
        mov es, ax
        xor di, di
        mov cx, [root_entries]
.search:
        push cx
        push di
        mov si, kern_name
        mov cx, 11
        repe cmpsb
        pop di
        pop cx
        je .found
        add di, 32
        loop .search
        mov si, msg_nokern
        jmp fail
.found:
        mov ax, [es:di+26]
        mov [cluster], ax
        mov ax, [hidden_sectors]
        add ax, [reserved_sectors]
        mov cx, [sectors_per_fat]
        mov bx, FAT_SEG
        call load_secs
        jc disk_err
.chain:
        mov ax, [cluster]
        cmp ax, 2
        jb done_load
%ifdef FAT16
        cmp ax, 0xfff8
        jae done_load
%else
        cmp ax, 0xff8
        jae done_load
%endif
        sub ax, 2
        xor bx, bx
        mov bl, [sectors_per_cluster]
        mul bx
        add ax, [data_lba]
        xor cx, cx
        mov cl, [sectors_per_cluster]
        mov bx, [dest_seg]
        push cx
        call load_secs
        pop cx
        jc disk_err
        mov ax, cx
        mov cl, 5
        shl ax, cl
        add [dest_seg], ax
        mov ax, [cluster]
        mov bx, FAT_SEG
        mov es, bx
%ifdef FAT16
        add ax, ax
        mov bx, ax
        mov ax, [es:bx]
%else
        mov bx, ax
        shr bx, 1
        add bx, ax
        mov ax, [es:bx]
        test word [cluster], 1
        jz .even
        mov cl, 4
        shr ax, cl
        jmp short .have
.even:  and ax, 0x0fff
.have:
%endif
        mov [cluster], ax
        jmp short .chain
done_load:
%ifdef FAT16
        mov si, msg_load
        call print
%endif
        mov dl, [drive_number]
        jmp KERNEL_SEG:0x0000
disk_err:
        mov si, msg_disk
fail:
        call print
        mov si, msg_key
        call print
        xor ah, ah
        int 0x16
        int 0x19
print:
        lodsb
        test al, al
        jz .done
        mov ah, 0x0e
        xor bx, bx
        int 0x10
        jmp short print
.done:  ret
; load_secs: ax=LBA cx=count bx=dest seg
load_secs:
        mov [ls_lba], ax
        mov [ls_count], cx
        mov [ls_seg], bx
.loop:
        cmp word [ls_count], 0
        je .ok
        mov ax, [ls_lba]
        xor dx, dx
        div word [sectors_per_track]
        inc dx
        mov [ls_sector], dl
        xor dx, dx
        div word [heads]
        mov [ls_head], dl
        mov bp, ax
        mov byte [ls_try], 4
.retry:
        mov ax, [ls_seg]
        mov es, ax
        xor bx, bx
        mov ax, bp
        mov ch, al
        mov cl, ah
        rol cl, 1
        rol cl, 1
        and cl, 0xc0
        or cl, [ls_sector]
        mov dh, [ls_head]
        mov dl, [drive_number]
        mov ax, 0x0201
        int 0x13
        jnc .next
        xor ah, ah
        mov dl, [drive_number]
        int 0x13
        dec byte [ls_try]
        jnz .retry
        stc
        ret
.next:
        add word [ls_seg], 0x20
        inc word [ls_lba]
        dec word [ls_count]
        jmp short .loop
.ok:    clc
        ret
%ifdef FAT16
msg_load   db "AMDesk...", 13, 10, 0
%endif
msg_nokern db "No AMDESK.SYS!", 0
msg_disk   db "Disk err!", 0
msg_key    db " [key]", 13, 10, 0
kern_name  db "AMDESK  SYS"
root_lba   dw 0
data_lba   dw 0
cluster    dw 0
dest_seg   dw KERNEL_SEG
ls_lba     dw 0
ls_count   dw 0
ls_seg     dw 0
ls_sector  db 0
ls_head    db 0
ls_try     db 0
        times 510-($-$$) db 0
        dw 0xaa55
