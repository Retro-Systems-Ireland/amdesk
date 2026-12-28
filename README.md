# AMDesk 1.0

![AMDesk logo](screenshots/amdesk-logo.png)

**AMDesk 1.0 by Steve O'Doherty - Retro Systems Ireland © 2026**

*Built for Amstrad Systems*

AMDesk 1.0 is a clean-room graphical desktop for the Amstrad PC1640
(8086, 640K), running on **AMDos 1.0**, its own DOS-compatible
operating system underneath. It boots from floppy or hard disk,
straight into a Program Manager-style desktop with group windows
(Main, Accessories, Games), File Manager windows, bevelled 3D
borders, centred title bars with system-menu box and
minimise/maximise arrows, menu bars, minimised icons along the
bottom of the desktop, a dithered grey background with centred
logo wallpaper, scrollbars with arrow buttons and an hourglass
pointer while programs launch. Original artwork throughout.

![Boot splash](screenshots/15-splash.png)

![Program Manager](screenshots/16-program-manager.png)

![Calculator](screenshots/17-calculator.png)

![CGA desktop](screenshots/19-cga-desktop.png)

## Features

- **AMDos 1.0**: FAT12 floppy / FAT16 hard disk, CONFIG.SYS,
  AUTOEXEC.BAT, batch files, redirection and pipes, environment,
  command history, INT 21h subset, .COM/.EXE loading, and the
  usual utilities (EDIT, FORMAT, FDISK, CHKDSK, ATTRIB, TREE,
  FIND, SORT, FC, MORE, MEM, SYS, LABEL, COMMAND). Glued forms
  such as `CD\AMDESK`, `CD..` and `CD.` work as in MS-DOS.
- **Desktop**: Program Manager groups, File Manager windows with
  icon/text views, sorting, copy/move/delete/rename, drag to
  Trash, double-click to launch DOS programs full-screen and
  return. Accessories: Calculator, Clock, Calendar, Notepad,
  Control Panel, and Minefield in the Games group.
- **Mouse and keyboard**: Amstrad bus mouse driver, serial and
  INT 33h fallbacks, full keyboard control (arrows + Enter,
  double Enter opens, F10 menus, Esc, Tab, Ctrl+Q). An
  **Exit to AMDos** desktop icon leaves the desktop, as do
  Ctrl+Q and the Desk menu.
- **Colour themes**: Classic Teal (default on colour),
  Amstrad Blue, CGA Punch, Mono Green and Mono Amber,
  selectable in Control Panel, applied live, saved as
  `THEME=` in `AMDESK.INI`. EGA colour (PC-ECD) renders full
  16-colour themes; CGA 640×200 renders a two-tone version;
  Hercules mono is unchanged. Splash and wallpaper follow
  the theme.
- **Right-click context menus** (right button, F9 or
  Shift+F10): desktop, file/icon and window-title menus,
  dismissed with Esc or click-away, repainting only the
  exposed rectangle.
- **Sound**: PC-speaker startup chime (original C–E–G–C
  arpeggio with echo tail, ~1.2s), short soft click/menu/
  Calculator ticks (700-900Hz, 15-25ms) and error beeps,
  non-blocking via PIT channel 2.
  `SOUND=ON/OFF` in `AMDESK.INI`, Control Panel toggle, and
  a `BEEP` speaker-test utility.
- **Boot splash**: graphical logo screen while the desktop loads
  (any key skips it). Text checkpoints before graphics mode and
  holding Shift at boot to skip AUTOEXEC to the AMDos prompt are
  unchanged, so a graphics failure never locks you out.
- **PC1512 support**: 8086, 512K base memory (640K upgraded
  also fine), CGA 640x200 two-tone desktop on CM/MM monitors,
  Amstrad mouse, native 360K setup disks. Memory footprint:
  AMDos kernel area ~148K, shell ~32K, desktop ~68K, leaving
  roughly 220K+ free for DOS programs on a 512K machine.
  Control Panel uses a compact layout at CGA height.
- **Installer**: setup menu with try-from-floppy mode (touches
  nothing), display-type selection, install to drive C: with
  typed-YES confirmation, two-disk 360K install with Disk 2
  prompt and verification, BOOTFIX boot-chain inspect/repair,
  and COMPLETE, a non-destructive updater that finishes or
  updates an existing install without formatting.

## Display types and DIP switches

The display type is auto-detected and can be overridden in Setup
(menu 7), in Control Panel, with `DISPLAY=` in `AMDESK.INI`, or
with `AMDESK /H`, `/E`, `/C`.

| Monitor | Setting | Graphics | PEGA1A DIP switches |
|---|---|---|---|
| PC-MD (mono) | Hercules/MDA | 720×348 | MDTEXT: SW1 off, SW2 off, SW3 on, SW4 off, SW5 on |
| PC-MD (mono) | EGA (colour path) | 640×350 | MDMONO is not the colour path; use Hercules on PC-MD |
| PC-ECD (colour) | EGA colour | 640×350 | ECD setting per machine manual |
| PC-CD (colour) | CGA | 640×200 | CD setting per machine manual |

On a PC-MD in MDTEXT mode EGA graphics modes cannot display;
AMDesk uses the Hercules 720×348 backend there, as GEM did.

## Install

Release assets are the zip, the disk images and `SHA256SUMS`:

- `amdesk-os-1.0.zip` — complete package (images, source, docs,
  screenshots, labels)
- `amdesk-setup-360k-disk1.img` / `amdesk-setup-360k-disk2.img` —
  360K setup disks (the PC1640's native format)
- `amdesk-setup-720k.img` — single 720K setup disk
- `amdesk-hd-30mb.img` — preinstalled 30 MB hard-disk image
- `SHA256SUMS` — checksums for the above

1. **Back up drive C: first** — a raw image of the whole disk.
   Installing erases everything on C:.
2. Write Setup Disk 1 to a floppy (or attach the image), boot
   from drive A:, and choose **1** to try the desktop from the
   floppy. Nothing is written to C:.
3. Check the display type in Setup menu 7 if auto-detection
   looks wrong for your monitor.
4. Only when backed up and happy, choose **3** to install to
   C:, type `YES`, and swap to Disk 2 when prompted.
5. Remove the setup disk and reboot from C:.

Updating an existing install: exit the desktop to AMDos (or hold
Shift at boot), put Setup Disk 2 in drive A:, run `A:\COMPLETE`,
and press Enter for Hercules/PC-MD (or choose E/C/A). COMPLETE
never formats and keeps your settings and files.

## Warnings

- Installing **erases drive C:**. Back it up as a raw image first.
- Writing a setup image to a floppy overwrites that floppy.
- Hold Shift at boot for the AMDos prompt if the desktop ever
  fails to appear; `MODETST` (including `MODETST /H`) diagnoses
  graphics stages, and Setup menu 6 (BOOTFIX) inspects and
  repairs the boot chain without erasing anything.

## Graphical setup wizard

Setup Disk 1 (and the 720K disk) boots into a Windows-style
graphical setup wizard: welcome screen with the AMDesk logo,
scrollable licence (Accept required; Decline exits Setup
safely; Full Text button shows the complete GPLv3), options
for display type, colour theme, boot default and PC-speaker
sound, a destructive-install warning that still requires
typing YES with Cancel as the default, a progress bar with
percentage and current file, a graphical Setup Disk 2 swap
prompt, and a completion screen. Mouse and keyboard
(Tab/arrows/Enter/Esc) both work. Try Desktop, AMDos Prompt,
Boot Repair and Text Setup are on the welcome screen;
`SETUP /T` forces the text menu, and graphics failure falls
back to it automatically.

## Licence and copyright

Copyright © 2026 Steve O'Doherty - Retro Systems Ireland

AMDesk 1.0 and AMDos 1.0 are free software under the GNU General
Public License version 3 only (**GPL-3.0-only**). See
`docs/LICENSE.TXT` / `docs/COPYING`, with an additional
attribution term under GPLv3 section 7(b): forks and modified
versions must preserve the copyright notices and display
"Based on AMDesk by Steve O'Doherty - Retro Systems Ireland"
in the About screen and documentation, must not imply
endorsement by the original author, and should use a
different name.

Independent clean-room software. Not affiliated with or endorsed
by Amstrad, Microsoft or Digital Research. All artwork is
original.


## Boot menu

After the AMDos banner a text menu offers **1. Boot to
AMDesk** or **2. Boot to AMDos**, counting down 30 seconds
to AMDesk by default. Press 1/Enter for the desktop
immediately, 2/Esc for the AMDos prompt, or any other key
to pause the countdown. Edit `C:\AMDESK\AMDESK.INI` to
change it: `BOOT=DESK` or `BOOT=DOS`, `BOOTTIME=30`
(seconds, 0 = no wait). `AMDESK /Q` skips the menu, and
holding Shift at boot still skips AUTOEXEC entirely.

## Roadmap

Planned for a future release (AMDesk 1.1 / VGA edition):

- **VGA/SVGA 256-colour display backend** — Mode 13h
  (320×200, 256 colours) and VESA 640×480×256, for
  VGA-equipped machines: a PC1640 with an ISA VGA card
  fitted and the onboard graphics disabled, later Amstrads
  (PC2086/2286/2386), and generic VGA PCs.
- **256-colour themes, wallpaper and icons** on that
  backend, alongside the existing Hercules/EGA/CGA themes.

Note: the native Amstrad graphics cannot do 256 colours.
Hercules is monochrome, CGA high-resolution is two-colour,
and EGA shows 16 colours at once from a palette of 64 — so
256 colours needs VGA hardware, not just software. The
desktop is already structured around display backends, so
this is an addition, not a rewrite.
