AMDesk 1.0 by Steve O'Doherty - Retro Systems Ireland (C) 2026
============================================

A clean-room DOS-compatible operating system with a GEM-style
graphical desktop, built for the Amstrad PC1640:
8086 at 8 MHz, 640K RAM, Amstrad two-button mouse, floppy
drive A: and a hard disk as drive C:. Graphics are
auto-detected: Hercules 720x348 (PC-MD mono monitor),
EGA 640x350 (PC-ECD), or CGA 640x200 (PC-CD).

Open source software under the GNU General Public License,
version 3 only (GPL-3.0-only), with an additional
attribution term under GPLv3 section 7(b): forks must
preserve copyright and display 'Based on AMDesk by Steve
O'Doherty - Retro Systems Ireland' in About/docs, must
not imply endorsement, and should use a different name.
See LICENSE.TXT.

Independent clean-room software. Not affiliated with Amstrad,
Microsoft or Digital Research. It does not run GEM .APP
programs; it runs DOS .COM/.EXE programs and batch files.

BEFORE YOU INSTALL - READ THIS
------------------------------
1. Back up drive C: first. Installing ERASES drive C:
   completely, including your current DOS/GEM system.
2. Test from the floppy disk first. Boot Setup Disk 1
   (360K) or the 720K setup disk, and choose menu option 1
   to run the desktop without installing. Nothing is
   written to C:.
3. Only install (menu option 3) after the backup and the
   floppy test. The installer asks you to type YES before
   it touches C:, and defaults to cancel.
4. Display type: setup menu option 7. Auto-detect is the
   default; override to Hercules/MDA mono (PC-MD), EGA
   (PC-ECD) or CGA (PC-CD) if needed. The choice is saved
   as DISPLAY= in AMDESK.INI and can be changed later in
   the desktop Control Panel.

FILES IN THIS PACKAGE
---------------------
amdesk-setup-720k.img        Setup disk (720K, all-in-one)
amdesk-setup-360k-disk1.img  360K setup disk 1 (boot + core)
amdesk-setup-360k-disk2.img  360K setup disk 2 (utilities/docs;
                             also finishes a partial install)
amdesk-hd-30mb.img           Preinstalled 30 MB hard-disk image
                             for emulators / a spare hard disk
amdesk-os-1.0.zip            Everything, including source code
SHA256SUMS                   Checksums

QUICK START
-----------
Boot the PC1640 from Setup Disk 1 (or the 720K disk) in
drive A:. A graphical setup wizard starts (welcome,
scrollable licence - Accept to install, Decline exits
safely - options, typed-YES warning, progress bar).
Text Setup / SETUP /T gives the text menu, which offers: run desktop from floppy,
DOS prompt, install to C:, startup choice, licence, boot
repair, and display type. Installing from 360K Disk 1:
setup will ask you to insert Setup Disk 2 in drive A:
and press Enter; it will not claim success until every
file is copied and verified. Remove the setup disk before
rebooting from C:.

UPDATING / FINISHING AN INSTALL (NO REINSTALL)
----------------------------------------------
To update an existing install, or finish one that skipped
the Disk 2 utilities, without erasing anything: boot from
C:, exit the desktop to AMDos (Ctrl+Q or hold Shift at boot),
put Setup Disk 2 in drive A:, and run A:\COMPLETE. It
updates the kernel, desktop and MODETST, copies only the
missing files, verifies sizes, asks the display type
(Enter = Hercules/PC-MD), and never formats or overwrites
your settings or files.
Blank screen from C:? Boot Disk 1 menu 6 = BOOTFIX
(inspect/repair boot chain, no erase). Hold Shift at
boot to skip AUTOEXEC to AMDos, then run MODETST.
Desktop blank on PC-MD: the desktop uses Hercules
graphics there, because EGA modes cannot display when
the machine is set for the mono monitor. Force it with
AMDESK /H, or set DISPLAY=HERCULES in AMDESK.INI.

AMDesk 1.0 is the desktop; AMDos 1.0 is the DOS
underneath. Splash and wallpaper show the logo and
"Built for Amstrad Systems" (any key skips the splash).
Program Manager opens with Main, Accessories and Games
groups - double-click a group, then a program. Minimised
windows sit along the bottom by A:, C:, "Exit to AMDos"
and Trash.

Keys: arrows + Enter (double Enter opens), F10 menus,
Esc closes, Tab switches, Ctrl+Q exits to AMDos.

ACCEPTANCE TEST
---------------
1. Boot the setup disk: setup menu appears.
2. Option 1: desktop appears, A: window lists files.
3. Desk menu > Calculator: 7 + 5 = shows 12.
4. Double-click HELLO.COM: message, returns to desktop.
5. Option 2 (after exiting desktop): DIR, TYPE README.TXT,
   EDIT TEST.TXT, VER all work.
6. Only after backing up C:: install, remove the setup
   disk, reboot from C: to the desktop.

See MANUAL.TXT for commands, settings and troubleshooting.
