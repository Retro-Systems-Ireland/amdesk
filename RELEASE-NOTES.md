# AMDesk 1.0 — Release Notes

**AMDesk 1.0 by Steve O'Doherty - Retro Systems Ireland © 2026**


## Fix update (same version, rebuilt)

- Drive icons: single-click selects, double-click opens.
  Opening A:/C: waits for the mouse button to be released,
  shows an hourglass while reading, and a drive that is not
  ready gives a Retry/Cancel dialog (Esc cancels) instead of
  appearing to hang. Directory/FAT scans are bounded in the
  kernel, so a corrupt disk cannot loop forever.
- Closing or minimising a window repaints only the exposed
  region, once (occlusion-aware), not every window.
- Folder windows show up to 40 items; Notepad about 700 bytes
  (desktop segment space).

*Built for Amstrad Systems*

First public release of AMDesk 1.0, a clean-room graphical
desktop for the Amstrad PC1640, on AMDos 1.0, its own
DOS-compatible operating system underneath. GPL-3.0-only, with a GPLv3 section 7(b) attribution
additional term (forks must preserve copyright, display
"Based on AMDesk by Steve O'Doherty - Retro Systems Ireland"
in About/documentation, not imply endorsement, and should
use a different name).

New: Windows-style graphical setup wizard on Setup Disk 1 /
720K disk - welcome, scrollable licence with Accept/Decline
and full-text viewer, display/theme/boot/sound options,
typed-YES destructive warning (Cancel default), progress
bar, graphical Disk 2 prompt and completion screen. Mouse
and keyboard; text setup remains as fallback (SETUP /T).
Independent clean-room software, not affiliated with or endorsed
by Amstrad, Microsoft or Digital Research.

## Highlights

- Program Manager-style desktop: Main, Accessories and Games
  group windows, File Manager windows, bevelled borders,
  centred titles, system-menu box, minimise/maximise arrows,
  menu bars, minimised icons along the bottom, dithered grey
  background with centred logo wallpaper ("Built for Amstrad
  Systems"), scrollbar arrow buttons, hourglass pointer.
- Graphical boot splash while the desktop loads (any key
  skips); text checkpoints and Shift-skip to the AMDos prompt
  unchanged.
- Text boot menu after the AMDos banner: 1. Boot to AMDesk /
  2. Boot to AMDos, 30-second countdown to the AMDesk default
  (1/Enter immediate, 2/Esc for the prompt, any other key
  pauses). Configurable in AMDESK.INI with BOOT=DESK/DOS and
  BOOTTIME=seconds (0 = no wait); AMDESK /Q skips the menu.
- Real-hardware optimisation pass (PC1640, 8086 8 MHz,
  Hercules): byte-wide fills/dither/text blits instead of
  per-pixel drawing, clip-region partial redraws, save-under
  mouse pointer that only touches its own 16x3-byte area,
  outline-only window dragging, single startup scene draw,
  splash drawn once. Mouse movement no longer repaints the
  desktop. Second pass after real-hardware feedback: folder/
  window opening paints only the new window directly (no
  background or underlying windows), drag-drop repaints only
  the exposed strips of the old position, focus/selection/
  menu changes repaint title/content/menu rectangles only,
  fills use rep stosb, and row addresses come from a
  precomputed table - no top-to-bottom sweep on opening,
  dragging, menus or focus change.
- Right-click context menus (Amstrad right button, F9 or
  Shift+F10): desktop (Program Manager, Control Panel/
  themes, Sound on/off, Exit to AMDos), files/icons (Open,
  Delete to Trash with confirmation - system files refused,
  Properties), window title (Restore/Minimise/Maximise/
  Close). Esc or click-away dismisses; only the exposed
  rectangle is repainted.
- Colour themes: Classic Teal (default on colour: teal
  desktop, navy active titles, light grey windows, white
  work areas), Amstrad Blue, CGA Punch (black desktop, cyan/
  magenta highlights), Mono Green and Mono Amber. Selected
  in Control Panel, applied live, saved as THEME= in
  AMDESK.INI and preserved by COMPLETE updates. EGA colour
  640x350 (PC-ECD) renders full 16-colour themes using
  write-mode-2 byte writes, so colour costs the same
  byte-wide drawing as mono; CGA 640x200 renders a two-tone
  version in the theme foreground colour; Hercules mono is
  unchanged. Boot splash and wallpaper logo are themed and
  the pointer stays visible on every theme.
- PC speaker sound: original retro startup chime (rising
  C-E-G-C arpeggio with detuned echo tail, about 1.2s),
  short soft click (800Hz, 20ms), menu (700Hz, 25ms) and
  Calculator (900Hz, 15ms) ticks, and short error beeps.
  Ticks replace any queued sound so they never stack or
  lag input; timing uses the PIT counter, not 55ms ticks.
  Non-blocking note queue on PIT channel 2; speaker gate
  restored afterwards. SOUND=ON/OFF in AMDESK.INI (default
  ON), Control Panel toggle, BEEP utility to test.
  Audibility cannot be proven in emulation; report back
  from real hardware.
- PC1512 compatibility: 8086/512K, CGA 640x200 path,
  Amstrad mouse, 360K disks; desktop memory block reduced
  to ~68K so kernel+shell+desktop leave ~220K+ for programs
  on a 512K machine. Compact Control Panel at CGA height.
- Accessories: Calculator, Clock, Calendar, Notepad, Control
  Panel, Minefield. Exit to AMDos desktop icon, Ctrl+Q and
  Desk-menu exit.
- Display selection built in: Hercules/MDA mono 720×348
  (PC-MD), EGA colour 640×350 (PC-ECD),
  CGA 640×200 (PC-CD), with auto-detection and manual override
  in Setup, Control Panel, `AMDESK.INI` (`DISPLAY=`) and
  `AMDESK /H /E /C` switches. On a PC-MD in MDTEXT mode the
  Hercules backend is used, as GEM did, because EGA modes
  cannot display there.
- AMDos 1.0 shell: FAT12/FAT16, batch, redirection, pipes,
  INT 21h subset, .COM/.EXE, full utility set, and MS-DOS
  glued forms (`CD\AMDESK`, `CD..`, `CD.`).
- Amstrad bus mouse support with serial/INT 33h fallbacks and
  complete keyboard control.
- Safe installer: try-from-floppy mode, typed-YES install
  confirmation, verified two-disk 360K install, BOOTFIX
  boot-chain repair, and COMPLETE non-destructive updater
  (defaults to Hercules/PC-MD) for existing installs.

## Release assets

- `amdesk-os-1.0.zip` — complete package
- `amdesk-setup-360k-disk1.img`, `amdesk-setup-360k-disk2.img`
- `amdesk-setup-720k.img`
- `amdesk-hd-30mb.img` — preinstalled hard-disk image
- `SHA256SUMS`

## Warnings

Back up drive C: as a raw image before installing: installing
erases C:. Try the desktop from the setup floppy first.
Hold Shift at boot for the AMDos prompt if needed; MODETST and
BOOTFIX are included for diagnosis and repair.

## Known limits

One floppy drive plus one C: partition; 8.3 filenames; no
GEM .APP compatibility; CHKDSK is read-only. Hercules, CGA and
Amstrad-mouse behaviour on real hardware should be reported
back — emulation cannot prove period hardware timings.

## Roadmap

Planned for a future release (AMDesk 1.1 / VGA edition):
a VGA/SVGA 256-colour display backend (Mode 13h 320×200
and VESA 640×480×256) with 256-colour themes, wallpaper
and icons, for VGA-equipped machines — a PC1640 with an
ISA VGA card and onboard graphics disabled, later
Amstrads, and generic VGA PCs. Native Hercules/EGA/CGA
cannot do 256 colours (EGA: 16 colours at once from a
palette of 64), so this needs VGA hardware.
