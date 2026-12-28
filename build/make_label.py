#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# AMDesk OS printable label + cheat sheet (PNG + PDF).
import os
from PIL import Image, ImageDraw, ImageFont
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'dist')
F = '/usr/share/fonts/truetype/dejavu/DejaVuSans%s.ttf'
def font(sz, bold=False):
    return ImageFont.truetype(F % ('-Bold' if bold else ''), sz)
W, H = 1240, 1754  # A4 @150dpi
img = Image.new('RGB', (W, H), 'white')
d = ImageDraw.Draw(img)
d.rectangle([60, 60, W-60, 560], outline='black', width=5)
y = 95
for text, sz, bold in [
    ('AMDesk 1.0', 84, True),
    ("by Steve O'Doherty - Retro Systems Ireland (C) 2026", 34, False),
    ('Setup disks - 720K, or 360K Disk 1 + Disk 2', 38, False),
    ('For Amstrad PC1640 - 8086 - 640K - mono', 38, False),
    ('Open source - GNU GPLv3', 38, False),
    ('Boot Disk 1. Test from floppy before installing!', 40, True),
]:
    d.text((95, y), text, fill='black', font=font(sz, bold))
    y += sz + 28
y = 640
lines = [
    ('AMDesk 1.0 cheat sheet', 56, True),
    ('Setup menu: 1 desktop from floppy (safe)  2 AMDos prompt', 36, False),
    ('   3 install to C: (ERASES C: - back up C: first!)', 36, False),
    ('   4 startup choice  5 licence', 36, False),
    ('360K install: setup asks for Disk 2 - select the', 36, False),
    ('   Setup Disk 2 in drive A:, then press Enter.', 36, False),
    ('Finish partial install: boot C:, exit to AMDos,', 36, False),
    ('   select Disk 2, run A:\\COMPLETE. Boot repair:', 36, False),
    ('   Disk 1 menu 6 BOOTFIX. Graphics: MODETST.', 36, False),
    ('', 20, False),
    ('Desktop: mouse, or F10 menus + arrow keys + Enter', 36, False),
    ('Arrows move pointer, Enter clicks, double Enter opens', 36, False),
    ('Esc closes menu/window, Tab switches window, F1 help', 36, False),
    ('Ctrl+Q exits to AMDos. Drag files to copy, to Trash to delete.', 36, False),
    ('Desk menu: Calculator, Clock, Calendar, Notepad, Control Panel', 36, False),
    ('', 20, False),
    ('AMDos: DIR COPY DEL REN MD RD CD TYPE CLS VER DATE TIME', 36, False),
    ('EDIT FORMAT FDISK CHKDSK ATTRIB TREE FIND SORT FC MORE', 36, False),
    ('MEM SYS LABEL HELP. Batch files, > >> < and pipes work.', 36, False),
    ('Type AMDESK for desktop, SETUP for setup menu.', 36, False),
    ('', 20, False),
    ('Settings: C:\\AMDESK\\AMDESK.INI (PATTERN, MOUSE_SPEED,', 36, False),
    ('VIEW, SORT) - plain text, hand-editable.', 36, False),
    ('', 20, False),
    ('Acceptance test: boot Disk 1 > option 1 > desktop;', 36, False),
    ('Calculator 7+5=12; option 2; DIR, VER, CHKDSK, MEM, TREE.', 36, False),
    ('Install only after backing up drive C: first.', 36, False),
]
for text, sz, bold in lines:
    d.text((60, y), text, fill='black', font=font(sz, bold))
    y += sz + 16
os.makedirs(OUT, exist_ok=True)
img.save(os.path.join(OUT, 'amdesk-label-cheatsheet.png'))
img.save(os.path.join(OUT, 'amdesk-label-cheatsheet.pdf'),
         'PDF', resolution=150.0)
print('label written')
