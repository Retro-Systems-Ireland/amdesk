/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Steve O'Doherty - Retro Systems Ireland */
/* AMDesk OS setup: run from floppy, install to hard disk. */
#include "lib.h"
#include "gfxcore.h"
#include "bootsectors.h"
/* Graphical wizard state (defined with the wizard below). */
static int gfx_mode=0;
static void progress_set(int pct,const char*file);
static int prompt_disk2_gfx(void);
static char gfx_err[96];
static void fail_msg(const char*m){if(gfx_mode)scopy(gfx_err,m);else puts_(m);}

static u8 sector[512];
static int abs_read(int drv,u32 lba,u8*buf){
  struct Regs r;memset(&r,0,sizeof(r));
  r.ax=drv;r.cx=1;r.dx=(u16)lba;r.ds=my_ds();r.bx=(u16)buf;int25(&r);
  return (r.flags&1)?-1:0;
}
static int abs_write(int drv,u32 lba,u8*buf){
  struct Regs r;memset(&r,0,sizeof(r));
  r.ax=drv;r.cx=1;r.dx=(u16)lba;r.ds=my_ds();r.bx=(u16)buf;int26(&r);
  return (r.flags&1)?-1:0;
}
static void put16(u8*p,u16 v){p[0]=v;p[1]=v>>8;}
static void put32(u8*p,u32 v){p[0]=v;p[1]=v>>8;p[2]=v>>16;p[3]=v>>24;}
static void banner(void){
  cls_();
  puts_("================================================================\n");
  puts_("  AMDesk 1.0 by Steve O'Doherty - Retro Systems Ireland (C) 2026\n");
  puts_("  Open source software - GNU GPLv3\n");
  puts_("  For the Amstrad PC1640 (8086, 640K)\n");
  puts_("  Hercules / EGA / CGA graphics, auto-detected\n");
  puts_("================================================================\n\n");
}
static void licence(void){
  banner();
  puts_("LICENCE\n\n");
  puts_("AMDesk 1.0 and AMDos 1.0 are free software: you can redistribute it and/or\n");
  puts_("modify it under the terms of the GNU General Public License\n");
  puts_("as published by the Free Software Foundation, version 3\n");
  puts_("only (GPL-3.0-only).\n\n");
  puts_("This program is distributed in the hope that it will be\n");
  puts_("useful, but WITHOUT ANY WARRANTY; without even the implied\n");
  puts_("warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR\n");
  puts_("PURPOSE. See the GNU General Public License for details.\n\n");
  puts_("Additional term (GPLv3 section 7(b)): forks or\n");
  puts_("modified versions must preserve the copyright\n");
  puts_("notices and display 'Based on AMDesk by Steve\n");
  puts_("O'Doherty - Retro Systems Ireland' in the About\n");
  puts_("screen and documentation, must not imply\n");
  puts_("endorsement, and should use a different name.\n\n");
  puts_("Full text is in LICENSE.TXT (720K disk / Disk 2,\n");
  puts_("and installed to C:\\AMDESK\\LICENSE.TXT).\n");
  puts_("Independent clean-room software. Not affiliated with\n");
  puts_("Amstrad, Microsoft or Digital Research.\n\n");
  puts_("Press a key to return to the menu.");
  getkey();
}
static int format_hd(u32 part_lba,u32 total_secs,int spt,int heads){
  int spc=2,root_entries=512,spf=1,i;
  u32 clusters;
  for(i=0;i<10;i++){
    int root_secs=root_entries*32/512;
    u32 data_secs=total_secs-1-2*spf-root_secs;
    int need;
    clusters=data_secs/spc;
    need=(int)(((clusters+2)*2+511)/512);
    if(need<=spf)break;
    spf=need;
  }
  memcpy(sector,boot16_code,512);
  put16(sector+11,512);sector[13]=spc;put16(sector+14,1);sector[16]=2;
  put16(sector+17,root_entries);
  put16(sector+19,total_secs<65536?(u16)total_secs:0);
  sector[21]=0xf8;put16(sector+22,spf);put16(sector+24,spt);
  put16(sector+26,heads);put32(sector+28,part_lba);
  put32(sector+32,total_secs>=65536?total_secs:0);
  sector[36]=0x80;sector[38]=0x29;put32(sector+39,0x20261226UL);
  memcpy(sector+43,"AMDESK OS  ",11);
  memcpy(sector+54,"FAT16   ",8);
  sector[510]=0x55;sector[511]=0xaa;
  if(abs_write(2,part_lba,sector))return -1;
  for(i=0;i<spf;i++){
    memset(sector,0,512);
    if(i==0){put16(sector,0xfff8);put16(sector+2,0xffff);}
    if(abs_write(2,part_lba+1+i,sector))return -1;
    if(abs_write(2,part_lba+1+spf+i,sector))return -1;
    if(gfx_mode)progress_set(5+(i*15)/spf,"Formatting drive C:");
    else printf_("\rFormatting C:... %d%%",(i*100)/spf);
  }
  for(i=0;i<root_entries*32/512;i++){
    memset(sector,0,512);
    if(i==0){memcpy(sector,"AMDESK OS  ",11);sector[11]=0x08;}
    if(abs_write(2,part_lba+1+2*spf+i,sector))return -1;
  }
  if(gfx_mode)progress_set(20,"Formatting drive C:");
  else puts_("\rFormatting C:... 100%\n");
  return 0;
}
/* Disk 1 files first, then Disk 2 files, so a 360K install
   swaps disks exactly once. */
static const char*copy_list[]={
 "AMDESK.COM","COMMAND.COM","EDIT.COM","FORMAT.COM","FDISK.COM",
 "HELLO.COM","SETUP.COM","BOOTFIX.COM","MODETST.COM","README.TXT",
 "CHKDSK.COM","ATTRIB.COM","TREE.COM","FIND.COM","SORT.COM","FC.COM",
 "MORE.COM","MEM.COM","SYS.COM","LABEL.COM","HELLO.EXE",
 "BEEP.COM","MANUAL.TXT","LICENSE.TXT",NULL
};
static void remount_a(void){
  struct Regs r;memset(&r,0,sizeof(r));
  r.ax=0xf100;r.ds=my_ds();r.es=my_ds();int21(&r);
}
/* Ask for Setup Disk 2 and verify it by its tag file.
   Returns 0 when disk 2 is in drive A:, -1 if user cancels. */
static int prompt_disk2(void){
  if(gfx_mode)return prompt_disk2_gfx();
  for(;;){
    int k;
    puts_("\n****************************************************\n");
    puts_("** Insert AMDesk Setup Disk 2 in drive A:        **\n");
    puts_("** Then press Enter. Press Esc to cancel.        **\n");
    puts_("****************************************************\n");
    k=getkey();
    if((k&0xff)==27)return -1;
    remount_a();
    if(file_exists("A:\\DISK2.TAG")){
      puts_("Setup Disk 2 found. Continuing...\n");
      return 0;
    }
    puts_("\nThat is not AMDesk Setup Disk 2 (no DISK2.TAG).\n");
    puts_("Check the disk in drive A: and try again.\n");
  }
}
static int write_text_file(const char*path,const char*text){
  int h=dos_create(path);
  if(h<0)return -1;
  dos_write(h,text,slen(text));
  dos_close(h);
  return 0;
}
static int display_choice=0; /*0 auto 1 hercules 2 ega 3 cga*/
static const char*display_name(int d){
  return d==1?"Hercules/MDA mono (PC-MD)":
         d==2?"EGA (PC-ECD)":d==3?"CGA (PC-CD)":"Auto-detect";
}
static const char*display_ini(int d){
  return d==1?"HERCULES":d==2?"EGA":d==3?"CGA":"AUTO";
}
static void display_menu(void){
  int k;
  banner();
  puts_("DISPLAY TYPE\n\n");
  puts_("AMDesk auto-detects the display from the BIOS mode\n");
  puts_("and equipment word. Override here if needed; the\n");
  puts_("choice is saved as DISPLAY= in AMDESK.INI and can\n");
  puts_("be changed later in the desktop Control Panel.\n\n");
  puts_("  1  Auto-detect (recommended)\n");
  puts_("  2  Hercules/MDA mono - PC-MD monitor\n");
  puts_("  3  EGA colour - PC-ECD monitor\n");
  puts_("  4  CGA - PC-CD monitor\n\n");
  printf_("Current: %s\n\nPress 1-4, or Enter to keep: ",
         display_name(display_choice));
  k=getkey();
  if(k>='1'&&k<='4')display_choice=(k=='1')?0:(k-'1');
}
static int install2(int desktop_boot,int confirmed){
  char input[16];int li=0;int k;
  u32 total_secs=61440;
  int spt=63,heads=16,i;
  if(!confirmed){
  banner();
  puts_("INSTALL TO DRIVE C: (HARD DISK)\n\n");
  puts_("************************************************************\n");
  puts_("** WARNING: THIS ERASES EVERYTHING ON DRIVE C:          **\n");
  puts_("** Your current DOS/GEM system and all files will be    **\n");
  puts_("** destroyed. Back up drive C: first, and test AMDesk   **\n");
  puts_("** from the floppy disk before doing this.               **\n");
  puts_("************************************************************\n\n");
  printf_("Startup choice: %s\n\n",desktop_boot?
    "boot straight to desktop":"boot to AMDos prompt");
  puts_("Type YES (in capitals) and press Enter to erase C:,\n");
  puts_("or just press Enter to cancel: ");
  for(;;){
    k=getkey();
    if((k&0xff)==13){putc_('\n');break;}
    if((k&0xff)==8&&li>0){li--;puts_("\b \b");continue;}
    if((k&0xff)>=32&&li<15){input[li++]=(char)k;putc_((char)k);}
  }
  input[li]=0;
  if(scmp(input,"YES")!=0){
    puts_("\nCancelled. Nothing was changed.\n");
    puts_("Press a key to return to the menu.");
    getkey();
    return 0;
  }
  } /* confirmed graphically: typed YES already checked */
  /* geometry */
  {struct Regs r;memset(&r,0,sizeof(r));
   r.ax=0x0800;r.dx=0x0080;r.ds=my_ds();r.es=my_ds();int13(&r);
   if(!(r.flags&1)){
     heads=(r.dx>>8)+1;spt=r.cx&0x3f;
     if(!spt)spt=63;if(!heads)heads=16;
     total_secs=(u32)((r.cx>>8)+(((r.cx&0xc0)<<2))+1)*heads*spt;
     if(total_secs>65535)total_secs=65535;
     if(total_secs<8192)total_secs=61440;
   }
  }
  if(gfx_mode)progress_set(2,"Writing partition table...");
  else{
    printf_("\nDisk geometry: %d heads, %d sectors/track, %lu sectors\n",
      heads,spt,total_secs);
    puts_("Writing partition table...\n");
  }
  memcpy(sector,mbr_code,512);
  memset(sector+446,0,64);
  sector[446]=0x80;
  sector[447]=(u8)((63/spt)%heads);
  sector[448]=(u8)((63%spt)+1);
  sector[449]=(u8)(63/(spt*heads));
  sector[450]=0x06;sector[451]=0xfe;sector[452]=0xff;sector[453]=0xff;
  put32(sector+454,63);
  put32(sector+458,total_secs-63);
  sector[510]=0x55;sector[511]=0xaa;
  if(abs_write(2,0,sector)){fail_msg("ERROR writing partition table");goto fail;}
  if(format_hd(63,total_secs-63,spt,heads)){fail_msg("ERROR formatting drive C:");goto fail;}
  /* The kernel's drive C: mount caches the old volume; reboot is
     required before copying if C: was previously mounted. We copy
     now and verify; if copy fails the user reboots from floppy and
     chooses Install again (format is idempotent). */
  {struct Regs r;memset(&r,0,sizeof(r));r.ax=0xf101;r.ds=my_ds();r.es=my_ds();int21(&r);
   if(r.flags&1){fail_msg("ERROR remounting C: after format");goto fail;}}
  if(gfx_mode)progress_set(22,"Creating C:\\AMDESK ...");
  else{puts_("Creating C:\\AMDESK ...\n");puts_("Copying system files...\n");}
  dos_mkdir("C:\\AMDESK");
  if(gfx_mode)progress_set(24,"AMDESK.SYS");
  if(copy_file("A:\\AMDESK.SYS","C:\\AMDESK.SYS")){
    fail_msg("ERROR copying AMDESK.SYS");goto fail;
  }
  if(!gfx_mode)printf_("  AMDESK.SYS (%ld bytes)\n",file_size("C:\\AMDESK.SYS"));
  {int on_disk2=file_exists("A:\\DISK2.TAG");
  for(i=0;copy_list[i];i++){
    char src[40],dst[40];long ssz;
    scopy(src,"A:\\");scat(src,copy_list[i]);
    scopy(dst,"C:\\AMDESK\\");scat(dst,copy_list[i]);
    if(!file_exists(src)){
      if(!on_disk2){
        if(!gfx_mode)printf_("\n%s is on Setup Disk 2.\n",copy_list[i]);
        if(prompt_disk2()){
          fail_msg("Cancelled at the Disk 2 prompt. Core system "
            "installed; run A:\\COMPLETE from Setup Disk 2 to finish.");
          if(!gfx_mode){
            puts_("\nCancelled at the Disk 2 prompt.\n");
            puts_("The core system is installed but utilities are\n");
            puts_("missing. Reboot from C:, put Setup Disk 2 in\n");
            puts_("drive A:, exit to AMDos and run A:\\COMPLETE to\n");
            puts_("finish without reinstalling.\n");
          }
          goto fail;
        }
        on_disk2=1;
        i--;continue;
      }
      {char m[80];scopy(m,"ERROR: ");scat(m,copy_list[i]);
       scat(m," missing from Setup Disk 2");fail_msg(m);}
      goto fail;
    }
    ssz=file_size(src);
    if(gfx_mode){
      int total=0,j;for(j=0;copy_list[j];j++)total++;
      progress_set(25+(i*65)/total,copy_list[i]);
    }
    if(copy_file(src,dst)){
      {char m[80];scopy(m,"ERROR copying ");scat(m,copy_list[i]);
       fail_msg(m);}
      goto fail;
    }
    if(file_size(dst)!=ssz){
      {char m[80];scopy(m,"ERROR: ");scat(m,copy_list[i]);
       scat(m," copied size mismatch");fail_msg(m);}
      goto fail;
    }
    if(!gfx_mode)printf_("  %s (%ld bytes)\n",copy_list[i],file_size(dst));
  }}
  write_text_file("C:\\CONFIG.SYS",
    "FILES=20\r\nBUFFERS=10\r\nSHELL=C:\\AMDESK\\COMMAND.COM\r\n");
  if(desktop_boot)
    write_text_file("C:\\AUTOEXEC.BAT",
      "@ECHO OFF\r\nPATH C:\\AMDESK;C:\\DOS\r\n"
      "ECHO Starting AMDesk desktop. Hold Ctrl+Q in desktop to exit.\r\n"
      "C:\\AMDESK\\AMDESK.COM\r\n");
  else
    write_text_file("C:\\AUTOEXEC.BAT",
      "@ECHO OFF\r\nPATH C:\\AMDESK;C:\\DOS\r\n"
      "ECHO Type AMDESK for the desktop, HELP for commands.\r\n");
  if(gfx_mode)progress_set(92,"Writing settings...");
  {char ini[220];
   scopy(ini,"; AMDesk settings - hand-editable\r\n"
     "PATTERN=2\r\nMOUSE_SPEED=2\r\nVIEW=ICONS\r\nSORT=NAME\r\n"
     "DISPLAY=");
   scat(ini,display_ini(display_choice));
   scat(ini,"\r\nTHEME=");scat(ini,themes[theme_id].ini);
   scat(ini,"\r\nSOUND=");scat(ini,sound_on?"ON":"OFF");
   scat(ini,desktop_boot?"\r\nBOOT=DESK\r\nBOOTTIME=30\r\n"
                        :"\r\nBOOT=DOS\r\nBOOTTIME=30\r\n");
   write_text_file("C:\\AMDESK\\AMDESK.INI",ini);
  }
  /* verify the whole installed tree: nothing may be missing */
  if(gfx_mode)progress_set(95,"Verifying installed files...");
  if(file_size("C:\\AMDESK.SYS")<10000){
    fail_msg("ERROR: AMDESK.SYS did not verify.");goto fail;
  }
  for(i=0;copy_list[i];i++){
    char dst[40];
    scopy(dst,"C:\\AMDESK\\");scat(dst,copy_list[i]);
    if(!file_exists(dst)||file_size(dst)<=0){
      {char m[80];scopy(m,"ERROR: ");scat(m,copy_list[i]);
       scat(m," missing from installed system");fail_msg(m);}
      goto fail;
    }
  }
  if(gfx_mode){progress_set(100,"Installation complete and verified.");
    return 0;}
  puts_("\nInstallation complete and verified.\n\n");
  puts_("\nIMPORTANT: remove the setup disk from drive A: now,\n");
  puts_("then reboot. The machine should boot from C:.\n");
  puts_("If it boots from drive A: again, check the boot\n");
  puts_("order and that the setup disk is removed.\n\n");
  puts_("Press a key to reboot now (remove the disk first!).");
  getkey();
  {struct Regs r;memset(&r,0,sizeof(r));r.ds=my_ds();r.es=my_ds();int19_(&r);}
  return 0;
fail:
  if(gfx_mode)return 1; /* wizard shows gfx_err screen */
  puts_("\nInstallation did NOT complete. Nothing is hidden:\n");
  puts_("see the error above. Drive C: may be partly installed.\n");
  puts_("Either reboot from Setup Disk 1 and install again, or\n");
  puts_("boot C:, select Setup Disk 2 and run A:\\COMPLETE.\n");
  puts_("Press a key to return to the menu.");
  getkey();
  return 1;
}

/* ---------- graphical setup wizard ----------
   Windows-style wizard drawn with the desktop's own gfxcore
   primitives: draw each screen once, repaint only the button
   or progress region that changed. Mouse (Amstrad/serial/
   INT33) and keyboard (Tab/arrows/Enter/Esc) both work.
   Esc on the welcome screen, the Text Setup button, SETUP /T
   or a graphics-mode mismatch all fall back to the text menu. */
#define WIZ_PROMPT 1
#define WIZ_TEXT   2
static int W_X,W_Y,W_W,W_H;
static int mouse_ready=0;
static int lh(void){return font_h+5;}
struct WBtn{int x,y,w,h,id;const char*label;};
static struct WBtn wbtns[10];
static int wbtn_n=0,wbtn_focus=0,wiz_lr=0,wiz_scroll=0;
static void draw_btn(int i){
  struct WBtn*b=&wbtns[i];
  set_col(TH.text,TH.win);
  fill_rect(b->x,b->y,b->w,b->h,0);
  bevel_rect(b->x,b->y,b->w,b->h,1);
  draw_text_center(b->x+b->w/2,b->y+(b->h-font_h)/2,b->label,1,0);
  if(i==wbtn_focus)rect(b->x+3,b->y+3,b->w-6,b->h-6,1);
}
static void draw_btns(void){int i;for(i=0;i<wbtn_n;i++)draw_btn(i);}
static void set_btns(struct WBtn*list,int n,int focus){
  int i;wbtn_n=n;wbtn_focus=focus;
  for(i=0;i<n;i++)wbtns[i]=list[i];
  draw_btns();
}
static void focus_to(int i){
  int old=wbtn_focus;
  if(i==old||i<0||i>=wbtn_n)return;
  wbtn_focus=i;
  cursor_hide();draw_btn(old);draw_btn(i);cursor_show();
}
/* Wait for a button activation. Returns button id, -1 for Esc,
   or 1000+key for other keys (typing, Left/Right when wiz_lr). */
static int wait_action(void){
  for(;;){
    int i;
    sound_poll();
    mouse_poll();
    cursor_update();
    for(i=0;i<wbtn_n;i++){
      struct WBtn*b=&wbtns[i];
      if(mx>=b->x&&mx<b->x+b->w&&my>=b->y&&my<b->y+b->h){
        focus_to(i);
        if((mbtn&1)&&!(mbtn_prev&1)){snd_click();return b->id;}
      }
    }
    if(key_ready()){
      int k=getkey();int a=k&0xff;int scan=(k>>8)&0xff;
      if(a==27)return -1;
      if(a==13||a==32){snd_click();return wbtns[wbtn_focus].id;}
      if(wiz_scroll&&(scan==80||scan==72||scan==81||scan==73))
        return 1000+scan;
      if(a==9||scan==80||scan==77){
        if(wiz_lr&&scan==77)return 1000+scan;
        focus_to((wbtn_focus+1)%wbtn_n);continue;
      }
      if(scan==72||scan==75){
        if(wiz_lr&&scan==75)return 1000+scan;
        focus_to((wbtn_focus+wbtn_n-1)%wbtn_n);continue;
      }
      return 1000+(a?a:scan);
    }
  }
}
static void draw_frame(const char*title){
  cursor_hide();
  W_W=SW-64;if(W_W>560)W_W=560;
  W_H=SH-36;if(W_H>308)W_H=308;
  W_X=(SW-W_W)/2;W_Y=(SH-W_H)/2;
  set_col(TH.desk2,TH.desk);
  pattern_rect(0,0,SW,SH,pattern_id);
  set_col(0,TH.win);
  fill_rect(W_X+5,W_Y+5,W_W,W_H,1);          /* shadow */
  set_col(TH.text,TH.win);
  fill_rect(W_X,W_Y,W_W,W_H,0);
  bevel_rect(W_X,W_Y,W_W,W_H,1);
  set_col(TH.title,TH.title_txt);
  fill_rect(W_X+3,W_Y+3,W_W-6,18,1);
  draw_text_center(W_X+W_W/2,W_Y+5,title,0,1);
  set_col(TH.text,TH.win);
  if(SH>=300)
    draw_text_center(W_X+W_W/2,W_Y+W_H-lh()-4,
      "Tab/arrows + Enter, or click.  Esc = back",1,0);
}
static void draw_lines(int x,int y,const char**lines,int n){
  int i;
  set_col(TH.text,TH.win);
  for(i=0;i<n;i++)draw_text(x,y+i*lh(),lines[i],1,0);
}
static int screen_welcome(void){
  static const char*intro[]={
    "Welcome to AMDesk Setup.",
    "AMDos underneath,",
    "AMDesk desktop on top.",
    "","Choose what to do:"};
  struct WBtn btns[6];
  int bx,bw,bh,gap,by,i;
  static const char*labels[6]={"Install AMDesk 1.0",
    "Try Desktop (no install)","AMDos Prompt",
    "Boot Repair (BOOTFIX)","Licence","Text Setup"};
  draw_frame("AMDesk 1.0 Setup");
  if(SH>=300){
    draw_logo(W_X+128,W_Y+108,1);
    set_col(TH.text,TH.win);
    draw_text_center(W_X+128,W_Y+176,"Built for Amstrad Systems",1,0);
    draw_lines(W_X+28,W_Y+196,intro,5);
    bx=W_X+292;bw=W_W-320;bh=30;gap=8;by=W_Y+52;
  }else{
    draw_logo(W_X+82,W_Y+66,0);
    set_col(TH.text,TH.win);
    draw_text_center(W_X+82,W_Y+108,"Built for Amstrad",1,0);
    draw_text_center(W_X+82,W_Y+108+lh(),"Systems",1,0);
    bx=W_X+172;bw=W_W-196;bh=19;gap=3;by=W_Y+30;
  }
  for(i=0;i<6;i++){
    btns[i].x=bx;btns[i].y=by+i*(bh+gap);btns[i].w=bw;
    btns[i].h=bh;btns[i].id=i+1;btns[i].label=labels[i];
  }
  set_btns(btns,6,0);
  cursor_show();
  return wait_action();
}
/* Scrollable licence: GPL-3.0 summary + section 7(b)
   attribution additional term. Accept is required to
   install; Decline exits Setup safely. Full text viewer
   streams LICENSE.TXT when it is on the current disk. */
static const char*lic_lines[]={
 "AMDesk 1.0 and AMDos 1.0",
 "Copyright (C) 2026 Steve O'Doherty -",
 "Retro Systems Ireland",
 "",
 "This program is free software: you",
 "can redistribute it and/or modify it",
 "under the terms of the GNU General",
 "Public License as published by the",
 "Free Software Foundation, version 3",
 "only (GPL-3.0-only), with the",
 "additional attribution term below",
 "under GPLv3 section 7(b).",
 "",
 "This program is distributed in the",
 "hope that it will be useful, but",
 "WITHOUT ANY WARRANTY; without even",
 "the implied warranty of",
 "MERCHANTABILITY or FITNESS FOR A",
 "PARTICULAR PURPOSE. See the GNU",
 "General Public License for details.",
 "",
 "ADDITIONAL TERM (GPLv3 section 7(b))",
 "- attribution: if you distribute a",
 "modified version or fork of this",
 "software, you must preserve the",
 "copyright notices above and display",
 "the following attribution in the",
 "About screen (or equivalent) and in",
 "the documentation:",
 "",
 "  Based on AMDesk by Steve",
 "  O'Doherty - Retro Systems Ireland",
 "",
 "You must not imply that the original",
 "author endorses your version, and",
 "modified versions should use a",
 "different name so users are not",
 "confused about what they are running.",
 "",
 "You should have received a copy of",
 "the GNU General Public License along",
 "with this program (LICENSE.TXT on",
 "Setup Disk 2 / the 720K disk, and",
 "installed to C:\\AMDESK\\LICENSE.TXT).",
 "If not, see <https://www.gnu.org/",
 "licenses/>.",
 "",
 "Independent clean-room software.",
 "Not affiliated with Amstrad,",
 "Microsoft or Digital Research.",
 "",
 "Press Accept to continue installing,",
 "or Decline to exit Setup safely.",
 "Nothing is changed by declining.",
 NULL};
static void draw_scrollbar(int x,int y,int h,int total,int vis,int off){
  int th,ty;
  set_col(TH.text,TH.work);
  fill_rect(x,y,14,h,0);
  bevel_rect(x,y,14,h,0);
  if(total<=vis)return;
  th=h*vis/total;if(th<14)th=14;
  ty=y+(h-th)*off/(total-vis);
  set_col(TH.text,TH.win);
  fill_rect(x+2,ty,10,th,0);
  bevel_rect(x+2,ty,10,th,1);
}
/* Full GPL text viewer: stream LICENSE.TXT, index line
   offsets in allocated memory, draw one page at a time. */
static void licence_full_text(void){
  static u32 offs[900];
  char line[64];
  int h,total=0,off=0,vis;
  long pos=0;
  h=dos_open("A:\\LICENSE.TXT",0);
  if(h<0)h=dos_open("C:\\AMDESK\\LICENSE.TXT",0);
  draw_frame("GNU GPLv3 - Full Text");
  if(h<0){
    {static const char*nl[4]={"LICENSE.TXT is not on this disk.",
      "It is on Setup Disk 2 and the",
      "720K setup disk, and is installed",
      "to C:\\AMDESK\\LICENSE.TXT."};
     draw_lines(W_X+36,W_Y+44,nl,4);}
    {struct WBtn b[1];
     b[0].x=W_X+W_W/2-55;b[0].y=W_Y+W_H-52;b[0].w=110;
     b[0].h=28;b[0].id=1;b[0].label="Back";
     if(SH<300){b[0].y=W_Y+W_H-30;b[0].h=22;}
     set_btns(b,1,0);cursor_show();wait_action();}
    return;
  }
  /* index line starts (truncate long lines at draw time) */
  offs[total++]=0;
  for(;;){
    char buf[512];int n=dos_read(h,buf,512),i;
    if(n<=0)break;
    for(i=0;i<n;i++){
      pos++;
      if(buf[i]=='\n'&&total<900)offs[total++]=(u32)pos;
    }
  }
  vis=(W_H-110)/lh();if(vis<4)vis=4;
  for(;;){
    struct WBtn b[1];int i,act;
    draw_frame("GNU GPLv3 - Full Text");
    set_col(TH.text,TH.win);
    for(i=0;i<vis&&off+i<total;i++){
      int n;
      dos_seek(h,(long)offs[off+i],0);
      n=dos_read(h,line,56);
      if(n<0)n=0;
      line[n]=0;
      {int j;for(j=0;line[j];j++)
         if(line[j]=='\n'||line[j]=='\r'||line[j]=='\t'){
           line[j]=0;break;}}
      draw_text(W_X+28,W_Y+34+i*lh(),line,1,0);
    }
    draw_scrollbar(W_X+W_W-36,W_Y+34,vis*lh(),total,vis,off);
    b[0].x=W_X+W_W/2-55;b[0].y=W_Y+W_H-52;b[0].w=110;
    b[0].h=28;b[0].id=1;b[0].label="Back";
    if(SH<300){b[0].y=W_Y+W_H-30;b[0].h=22;}
    set_btns(b,1,0);cursor_show();
    wiz_scroll=1;act=wait_action();wiz_scroll=0;
    if(act==1||act==-1)break;
    if(act>1000){
      int sc=act-1000;
      if(sc==80)off++;                 /* Down */
      else if(sc==72)off--;            /* Up */
      else if(sc==81)off+=vis;         /* PgDn */
      else if(sc==73)off-=vis;         /* PgUp */
      if(off>total-vis)off=total-vis;
      if(off<0)off=0;
    }
  }
  dos_close(h);
}
static int screen_licence(void){
  int total=0,off=0,vis;
  while(lic_lines[total])total++;
  vis=(W_H-110)/lh();
  /* W_H set by draw_frame; compute after first frame */
  for(;;){
    struct WBtn btns[3];
    int i,act,by;
    draw_frame("Licence - Please Read");
    vis=(W_H-118)/lh();if(vis<4)vis=4;
    if(off>total-vis)off=total-vis;
    if(off<0)off=0;
    set_col(TH.text,TH.win);
    for(i=0;i<vis&&off+i<total;i++)
      draw_text(W_X+36,W_Y+34+i*lh(),lic_lines[off+i],1,0);
    draw_scrollbar(W_X+W_W-36,W_Y+34,vis*lh(),total,vis,off);
    draw_text(W_X+36,W_Y+34+vis*lh()+4,
      "Up/Down/PgUp/PgDn to scroll",1,0);
    by=W_Y+W_H-52;
    btns[0].x=W_X+36;btns[0].y=by;btns[0].w=130;
    btns[0].h=28;btns[0].id=3;btns[0].label="Full Text";
    btns[1].x=W_X+W_W-292;btns[1].y=by;btns[1].w=130;
    btns[1].h=28;btns[1].id=1;btns[1].label="Accept";
    btns[2].x=W_X+W_W-148;btns[2].y=by;btns[2].w=112;
    btns[2].h=28;btns[2].id=2;btns[2].label="Decline";
    if(SH<300){
      btns[0].y=btns[1].y=btns[2].y=W_Y+W_H-30;
      btns[0].h=btns[1].h=btns[2].h=22;
    }
    set_btns(btns,3,1);
    cursor_show();
    wiz_scroll=1;act=wait_action();wiz_scroll=0;
    if(act==1)return 1;          /* Accept: continue */
    if(act==2||act==-1)return 3; /* Decline: exit Setup */
    if(act==3){licence_full_text();continue;}
    if(act>1000){
      int sc=act-1000;
      if(sc==80)off++;
      else if(sc==72)off--;
      else if(sc==81)off+=vis;
      else if(sc==73)off-=vis;
    }
  }
}
static const char*theme_full[5]={"Classic Teal","Amstrad Blue",
  "CGA Punch","Mono Green","Mono Amber"};
static void options_value(int row,char*buf){
  if(row==0)scopy(buf,display_name(display_choice));
  else if(row==1)scopy(buf,theme_full[theme_id]);
  else if(row==2)scopy(buf,boot_default_dos?"AMDos prompt":"AMDesk desktop");
  else scopy(buf,sound_on?"On (chime + clicks)":"Off");
}
static int opt_focus=4;
static int screen_options(void){
  static const char*rows[4]={"Display type:","Colour theme:",
    "Boot default:","PC speaker sound:"};
  for(;;){
    struct WBtn btns[6];
    char vals[4][40];
    int i,act,ry=W_Y+64,rh=(SH>=300)?44:26;
    draw_frame("Setup Options");
    set_col(TH.text,TH.win);
    draw_text(W_X+36,W_Y+34,"Click a value, or focus it and",1,0);
    draw_text(W_X+36,W_Y+34+lh(),"press Left/Right to change.",1,0);
    for(i=0;i<4;i++){
      options_value(i,vals[i]);
      set_col(TH.text,TH.win);
      draw_text(W_X+36,ry+i*rh+6,rows[i],1,0);
      btns[i].x=W_X+210;btns[i].y=ry+i*rh;
      btns[i].w=W_W-246;btns[i].h=(SH>=300)?30:20;
      btns[i].id=10+i;btns[i].label=vals[i];
    }
    btns[4].x=W_X+W_W-252;btns[4].y=W_Y+W_H-52;btns[4].w=110;
    btns[4].h=28;btns[4].id=1;btns[4].label="Next >";
    btns[5].x=W_X+W_W-128;btns[5].y=W_Y+W_H-52;btns[5].w=104;
    btns[5].h=28;btns[5].id=2;btns[5].label="Back";
    if(SH<300){btns[4].y=btns[5].y=W_Y+W_H-30;btns[4].h=btns[5].h=22;}
    set_btns(btns,6,opt_focus);
    cursor_show();
    wiz_lr=1;act=wait_action();wiz_lr=0;opt_focus=wbtn_focus;
    if(act==1||act==2||act==-1)return act;
    if(act>=10&&act<=13){
      int row=act-10;
      if(row==0){
        display_choice=(display_choice+1)%4;
        cursor_hide();
        gfx_force=display_choice;gfx_detected=0;gfx_init();
        mx=SW/2;my=SH/2;
      }else if(row==1){
        theme_id=(theme_id+1)%5;
        if(gfx_herc==0){cursor_hide();gfx_init();}
      }else if(row==2)boot_default_dos=!boot_default_dos;
      else{sound_on=!sound_on;if(sound_on)snd_click();}
      continue; /* redraw options screen with new value */
    }
    if(act>1000){ /* Left/Right on focused row: cycle it */
      int f=wbtn_focus;
      if(f<4){
        /* reuse click path by faking the row activation */
        struct WBtn save=wbtns[f];
        (void)save;
        if(f==0){
          display_choice=(display_choice+(act==1075?3:1))%4;
          cursor_hide();
          gfx_force=display_choice;gfx_detected=0;gfx_init();
          mx=SW/2;my=SH/2;
        }else if(f==1){
          theme_id=(theme_id+(act==1075?4:1))%5;
          if(gfx_herc==0){cursor_hide();gfx_init();}
        }else if(f==2)boot_default_dos=!boot_default_dos;
        else{sound_on=!sound_on;if(sound_on)snd_click();}
      }
    }
  }
}
static char yes_buf[8];
static void draw_yes_field(void){
  int fx=W_X+268,fy=W_Y+(SH>=300?196:118);
  cursor_hide();
  set_col(TH.text,TH.work);
  fill_rect(fx,fy,120,26,0);
  bevel_rect(fx,fy,120,26,0);
  draw_text(fx+10,fy+(26-font_h)/2,yes_buf,1,0);
  draw_text(fx+14+text_w(yes_buf),fy+(26-font_h)/2,"_",1,0);
  cursor_show();
}
static int screen_warning(void){
  static const char*lines[]={
    "WARNING: installing ERASES",
    "EVERYTHING on drive C:.",
    "",
    "Your current system and all files",
    "on C: will be destroyed.",
    "Back up drive C: first, and try",
    "the desktop from this disk before",
    "installing.",
    "",
    "Type YES in capitals to confirm:"};
  struct WBtn btns[2];
  int n=(SH>=300)?10:8;
  yes_buf[0]=0;
  for(;;){
    int act;
    draw_frame("Install to Drive C:");
    set_col(4,TH.win);
    draw_lines(W_X+36,W_Y+34,lines,n);
    btns[0].x=W_X+W_W-252;btns[0].y=W_Y+W_H-52;btns[0].w=110;
    btns[0].h=28;btns[0].id=1;btns[0].label="Install";
    btns[1].x=W_X+W_W-128;btns[1].y=W_Y+W_H-52;btns[1].w=104;
    btns[1].h=28;btns[1].id=2;btns[1].label="Cancel";
    if(SH<300){btns[0].y=btns[1].y=W_Y+W_H-30;btns[0].h=btns[1].h=22;}
    set_btns(btns,2,1);        /* Cancel is the default */
    draw_yes_field();
    cursor_show();
    for(;;){
      act=wait_action();
      if(act==-1||act==2)return 2;
      if(act==1){
        if(scmp(yes_buf,"YES")==0)return 1;
        snd_error();
        cursor_hide();
        set_col(4,TH.win);
        fill_rect(W_X+36,W_Y+W_H-52-lh()-6,W_W-72,lh()+4,0);
        set_col(4,TH.win);
        draw_text(W_X+36,W_Y+W_H-52-lh()-4,
          "Type YES in capitals first, or Cancel.",1,0);
        cursor_show();
        continue;
      }
      if(act>1000){
        int a=act-1000;int l=slen(yes_buf);
        if(a==8&&l>0)yes_buf[l-1]=0;
        else if(a>=32&&a<127&&l<6){
          yes_buf[l]=(char)a;yes_buf[l+1]=0;
        }
        draw_yes_field();
      }
    }
  }
}
/* Progress screen: bar + % + current file, updated in place. */
static int prog_pct=0;
static char prog_file[64];
static void progress_draw(void){
  int bx=W_X+48,bw=W_W-96,by=W_Y+(SH>=300?150:96),bh=26;
  char pct[8];int fw;
  cursor_hide();
  set_col(TH.text,TH.win);
  fill_rect(W_X+36,by-2*lh()-8,W_W-72,lh()+6,0);
  draw_text(W_X+36,by-2*lh()-6,prog_file,1,0);
  set_col(TH.text,TH.work);
  fill_rect(bx,by,bw,bh,0);
  bevel_rect(bx,by,bw,bh,0);
  fw=(bw-6)*prog_pct/100;
  if(fw>0){
    set_col(TH.hilite,TH.hilite_txt);
    fill_rect(bx+3,by+3,fw,bh-6,1);
  }
  pct[0]='0'+prog_pct/100;
  pct[1]='0'+(prog_pct/10)%10;
  pct[2]='0'+prog_pct%10;
  pct[3]='%';pct[4]=0;
  set_col(TH.text,TH.win);
  fill_rect(W_X+W_W/2-24,by+bh+8,48,lh()+4,0);
  draw_text_center(W_X+W_W/2,by+bh+10,pct,1,0);
  cursor_show();
}
static void progress_set(int pct,const char*file){
  if(!gfx_mode)return;
  if(pct<0)pct=0;if(pct>100)pct=100;
  prog_pct=pct;
  scopy(prog_file,file);
  sound_poll();
  progress_draw();
}
static void screen_progress(void){
  static const char*lines[]={
    "Installing AMDesk 1.0 to drive C:.",
    "Please wait - do not switch off."};
  draw_frame("Installing AMDesk");
  draw_logo(W_X+W_W/2,W_Y+(SH>=300?64:52),0);
  draw_lines(W_X+36,W_Y+(SH>=300?222:132),lines,2);
  prog_pct=0;scopy(prog_file,"Preparing...");
  progress_draw();
  cursor_show();
}
static int prompt_disk2_gfx(void){
  for(;;){
    struct WBtn btns[2];
    int dx=W_X+70,dy=W_Y+(SH>=300?96:52),dw=W_W-140,dh=(SH>=300)?128:104;
    int act;
    cursor_hide();
    set_col(0,TH.win);
    fill_rect(dx+5,dy+5,dw,dh,1);
    set_col(TH.text,TH.win);
    fill_rect(dx,dy,dw,dh,0);
    bevel_rect(dx,dy,dw,dh,1);
    set_col(TH.title,TH.title_txt);
    fill_rect(dx+3,dy+3,dw-6,18,1);
    draw_text_center(dx+dw/2,dy+5,"Insert Setup Disk 2",0,1);
    set_col(TH.text,TH.win);
    draw_text_center(dx+dw/2,dy+34,
      "Insert AMDesk Setup Disk 2",1,0);
    draw_text_center(dx+dw/2,dy+34+lh(),
      "in drive A:, then Continue.",1,0);
    btns[0].x=dx+dw/2-118;btns[0].y=dy+dh-44;btns[0].w=110;
    btns[0].h=28;btns[0].id=1;btns[0].label="Continue";
    btns[1].x=dx+dw/2+8;btns[1].y=dy+dh-44;btns[1].w=110;
    btns[1].h=28;btns[1].id=2;btns[1].label="Cancel";
    set_btns(btns,2,0);
    cursor_show();
    act=wait_action();
    if(act==-1||act==2)return -1;
    remount_a();
    if(file_exists("A:\\DISK2.TAG")){
      screen_progress();       /* erase dialog, restore bar */
      progress_draw();
      return 0;
    }
    snd_error();
    cursor_hide();
    set_col(4,TH.win);
    fill_rect(dx+8,dy+34+2*lh(),dw-16,lh()+4,0);
    draw_text_center(dx+dw/2,dy+34+2*lh()+2,
      "That is not Setup Disk 2.",1,0);
    cursor_show();
    /* loop redraws the dialog for another try */
  }
}
static int screen_complete(void){
  static const char*lines[]={
    "Installation complete and verified.",
    "",
    "IMPORTANT: remove the setup disk",
    "from drive A: now, then reboot.",
    "The machine should boot from C:",
    "to the boot menu, then AMDesk.",
    "",
    "If it boots from drive A: again,",
    "check the disk is removed and",
    "the boot order."};
  struct WBtn btns[2];
  draw_frame("Setup Complete");
  draw_logo(W_X+W_W/2,W_Y+(SH>=300?64:52),0);
  draw_lines(W_X+36,W_Y+(SH>=300?112:92),lines,(SH>=300)?7:5);
  btns[0].x=W_X+W_W-292;btns[0].y=W_Y+W_H-52;btns[0].w=150;
  btns[0].h=28;btns[0].id=1;btns[0].label="Reboot Now";
  btns[1].x=W_X+W_W-128;btns[1].y=W_Y+W_H-52;btns[1].w=104;
  btns[1].h=28;btns[1].id=2;btns[1].label="AMDos";
  if(SH<300){btns[0].y=btns[1].y=W_Y+W_H-30;btns[0].h=btns[1].h=22;}
  set_btns(btns,2,0);
  cursor_show();
  return wait_action();
}
static int screen_error(void){
  struct WBtn btns[1];
  char l1[64],l2[64];
  int i,split=-1;
  scopy(l1,gfx_err[0]?gfx_err:"Installation did not complete.");
  l2[0]=0;
  if(slen(l1)>46){
    for(i=46;i>20;i--)if(l1[i]==' '){split=i;break;}
    if(split>0){scopy(l2,l1+split+1);l1[split]=0;}
  }
  draw_frame("Setup Did Not Complete");
  set_col(4,TH.win);
  draw_text(W_X+36,W_Y+44,l1,1,0);
  if(l2[0])draw_text(W_X+36,W_Y+44+lh(),l2,1,0);
  {static const char*adv[4]={"Drive C: may be partly installed.",
    "Install again from Setup Disk 1, or",
    "boot C:, put Setup Disk 2 in drive",
    "A: and run A:\\COMPLETE."};
   draw_lines(W_X+36,W_Y+44+3*lh(),adv,4);}
  btns[0].x=W_X+W_W/2-55;btns[0].y=W_Y+W_H-52;btns[0].w=110;
  btns[0].h=28;btns[0].id=1;btns[0].label="OK";
  if(SH<300){btns[0].y=W_Y+W_H-30;btns[0].h=22;}
  set_btns(btns,1,0);
  cursor_show();
  return wait_action();
}
static int enter_gfx(int chime){
  gfx_force=display_choice;
  gfx_detected=0;
  gfx_init();
  if(gfx_herc==0&&bios_mode()!=0x10)return 0;
  if(gfx_herc==2&&bios_mode()!=0x06)return 0;
  mbtn=0;mbtn_prev=0;
  if(!mouse_ready){mouse_init();mouse_ready=1;}
  mx=SW/2;my=SH/2;cursor_x=mx;cursor_y=my;cursor_shown=0;
  if(mouse_kind==3){struct Regs r;memset(&r,0,sizeof(r));
    r.ax=4;r.cx=mx;r.dx=my;r.ds=my_ds();r.es=my_ds();int33(&r);}
  gfx_mode=1;
  if(chime)snd_chime();
  return 1;
}
static void exit_gfx(void){
  tone_stop();
  cursor_hide();
  if(mouse_ready){amstrad_mouse_remove();mouse_ready=0;}
  gfx_text();
  gfx_mode=0;
}
static void reboot_now(void){
  struct Regs r;
  exit_gfx();
  puts_("Remove the setup disk from drive A:, then rebooting...\n");
  memset(&r,0,sizeof(r));r.ds=my_ds();r.es=my_ds();int19_(&r);
}
/* Returns WIZ_PROMPT or WIZ_TEXT. */
static int wizard(void){
  if(!enter_gfx(1))return WIZ_TEXT;
  for(;;){
    int act=screen_welcome();
    if(act==-1||act==6){exit_gfx();return WIZ_TEXT;}
    if(act==3){exit_gfx();return WIZ_PROMPT;}
    if(act==2||act==4){
      exit_gfx();
      cls_();
      if(act==2){
        puts_("Starting desktop from floppy...\n");
        if(dos_exec("A:\\AMDESK.COM",
             display_choice==1?"/H":display_choice==2?"/E":
             display_choice==3?"/C":""))
          puts_("Cannot start A:\\AMDESK.COM\n");
      }else{
        if(dos_exec("A:\\BOOTFIX.COM",""))
          puts_("Cannot start A:\\BOOTFIX.COM\n");
        puts_("Press a key to return to Setup.");
        getkey();
      }
      if(!enter_gfx(0))return WIZ_TEXT;
      continue;
    }
    if(act==5||act==1){
      int a2=screen_licence();
      if(a2==3){exit_gfx();return WIZ_PROMPT;} /* Decline */
      if(a2!=1)continue;
      a2=screen_options();
      if(a2!=1)continue;
      if(screen_warning()!=1)continue;
      gfx_err[0]=0;
      screen_progress();
      if(install2(!boot_default_dos,1)==0){
        int a3=screen_complete();
        if(a3==1)reboot_now();
        exit_gfx();
        return WIZ_PROMPT;
      }
      screen_error();
      continue;
    }
  }
}
/* Text menu: fallback and escape hatch. Returns 0 for the
   AMDos prompt, 1 to enter the graphical wizard. */
static int text_menu(void){
  for(;;){
    int k;
    banner();
    puts_("What would you like to do?\n\n");
    puts_("  1  Run AMDesk desktop from this disk (no install)\n");
    puts_("  2  Go to AMDos prompt (no install)\n");
    puts_("  3  Install AMDesk 1.0 to drive C: (ERASES C:)\n");
    puts_("  4  Startup choice: ");
    puts_(boot_default_dos?"AMDos prompt":"desktop");
    puts_(" (press 4 to change)\n");
    puts_("  5  Read the licence\n");
    puts_("  6  Boot repair/diagnostic for C: (BOOTFIX, no erase)\n");
    puts_("  7  Display type: ");
    puts_(display_name(display_choice));
    puts_(" (press 7 to change)\n");
    puts_("  8  Graphical setup wizard\n");
    puts_("\nPress 1-8: ");
    k=getkey();
    putc_((char)k);putc_('\n');
    switch(k&0xff){
      case '1':
        cls_();
        puts_("Starting desktop from floppy...\n");
        if(dos_exec("A:\\AMDESK.COM",
             display_choice==1?"/H":display_choice==2?"/E":
             display_choice==3?"/C":""))
          puts_("Cannot start A:\\AMDESK.COM\n");
        break;
      case '2':
        cls_();
        puts_("AMDos prompt. Type SETUP to return here,\n");
        puts_("AMDESK for the desktop, HELP for commands.\n");
        return 0;
      case '3':
        install2(!boot_default_dos,0);
        break;
      case '4':
        boot_default_dos=!boot_default_dos;
        break;
      case '5':
        licence();
        break;
      case '7':
        display_menu();
        break;
      case '8':
        return 1;
      case '6':
        cls_();
        if(dos_exec("A:\\BOOTFIX.COM",""))
          puts_("Cannot start A:\\BOOTFIX.COM\n");
        puts_("Press a key to return to the menu.");
        getkey();
        break;
    }
  }
}
int main(void){
  int text_only=0,i;
  char*tail;
  /* sensible default: mono BIOS mode/equipment = Hercules */
  {struct Regs r;memset(&r,0,sizeof(r));r.ax=0x0f00;
   r.ds=my_ds();r.es=my_ds();int10(&r);
   if((r.ax&0xff)==7||((peekw(0x40,0x10)>>4)&3)==3)display_choice=1;}
  shrink_self(0x1100);
  tail=cmdtail();
  for(i=0;tail[i];i++){
    char c=tail[i];
    if(c=='T'||c=='t')text_only=1;
    if(c=='H'||c=='h')display_choice=1;
    if(c=='E'||c=='e')display_choice=2;
    if(c=='C'||c=='c')display_choice=3;
  }
  for(;;){
    if(text_only){
      if(text_menu()==0)return 0;
      text_only=0;
    }else{
      if(wizard()==WIZ_PROMPT){
        puts_("AMDos prompt. Type SETUP to return here,\n");
        puts_("AMDESK for the desktop, HELP for commands.\n");
        return 0;
      }
      text_only=1;
    }
  }
}
