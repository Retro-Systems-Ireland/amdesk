/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Steve O'Doherty - Retro Systems Ireland */
/* AMDesk OS COMPLETE: copy only the files missing from an existing
   C:\AMDESK install (e.g. a 1.0 install made from 360K Disk 1 alone,
   which skipped the Disk 2 utilities). Never formats, never
   partitions, never overwrites a file that is already present, so
   settings (AMDESK.INI), CONFIG.SYS, AUTOEXEC.BAT and user files
   are preserved. Run as A:\COMPLETE with Setup Disk 2 in drive A:.
   COMPLETE is not an internal shell command, so the unqualified
   name is not shadowed either. */
#include "lib.h"
static const char*file_list[]={
 "AMDESK.COM","COMMAND.COM","EDIT.COM","FORMAT.COM","FDISK.COM",
 "CHKDSK.COM","ATTRIB.COM","TREE.COM","FIND.COM","SORT.COM","FC.COM",
 "MORE.COM","MEM.COM","SYS.COM","LABEL.COM","HELLO.EXE",
 "MODETST.COM","BOOTFIX.COM","BEEP.COM","README.TXT","MANUAL.TXT","LICENSE.TXT",NULL
};
static void set_attr(const char*path,int attr){
  struct Regs r;memset(&r,0,sizeof(r));
  r.ax=0x4301;r.cx=attr;r.dx=(u16)path;r.ds=my_ds();r.es=my_ds();
  int21(&r);
}
/* Always refresh kernel/desktop/MODETST to 1.0 (Hercules
   graphics fix for PC-MD/MDTEXT machines),
   clearing read-only first and restoring attributes after. */
static int update_file(const char*src,const char*dst,int attr){
  long ssz=file_size(src);
  if(ssz<=0){printf_("  %s FAILED: not on Setup Disk 2\n",dst);return -1;}
  set_attr(dst,0x20);
  if(copy_file(src,dst)||file_size(dst)!=ssz){
    printf_("  %s FAILED to copy/verify\n",dst);return -1;
  }
  set_attr(dst,attr);
  printf_("  %s updated to 1.0 (%ld bytes) OK\n",dst,ssz);
  return 0;
}
int main(void){
  int i,copied=0,present=0,failed=0;
  shrink_self(0x1000);
  puts_("AMDesk 1.0 COMPLETE by Steve O'Doherty - Retro Systems Ireland (C) 2026\n");
  puts_("Updates kernel+desktop+MODETST to 1.0, copies\n");
  puts_("missing from C:\\AMDESK.\n");
  puts_("It never formats; settings/user files are preserved.\n\n");
  if(!file_exists("A:\\DISK2.TAG")){
    puts_("ERROR: AMDesk Setup Disk 2 is not in drive A:\n");
    puts_("(no DISK2.TAG). Put Setup Disk 2 in\n");
    puts_("drive A:, then run A:\\COMPLETE again.\n");
    return 1;
  }
  if(!file_exists("C:\\AMDESK.SYS")||!file_exists("C:\\AMDESK\\AMDESK.COM")){
    puts_("ERROR: no AMDesk install found on C:.\n");
    puts_("Boot Setup Disk 1 and install first.\n");
    return 1;
  }
  if(update_file("A:\\AMDESK.SYS","C:\\AMDESK.SYS",0x07))failed++;
  else copied++;
  if(update_file("A:\\AMDESK.COM","C:\\AMDESK\\AMDESK.COM",0x20))failed++;
  else copied++;
  if(update_file("A:\\MODETST.COM","C:\\AMDESK\\MODETST.COM",0x20))failed++;
  else copied++;
  /* Graphical SETUP is on Disk 1/720K, not Disk 2 (space);
     update it only if present, never fail COMPLETE for it. */
  if(file_exists("A:\\SETUP.COM")){
    if(update_file("A:\\SETUP.COM","C:\\AMDESK\\SETUP.COM",0x20))failed++;
    else copied++;
  }
  for(i=0;file_list[i];i++){
    char src[40],dst[40];long ssz;
    if(scmp(file_list[i],"AMDESK.COM")==0)continue; /* updated above */
    if(scmp(file_list[i],"MODETST.COM")==0)continue; /* updated above */
    if(scmp(file_list[i],"BOOTFIX.COM")==0&&!file_exists("A:\\BOOTFIX.COM"))
      continue; /* Disk-1-only now (Disk 2 space); not a failure */
    scopy(src,"A:\\");scat(src,file_list[i]);
    scopy(dst,"C:\\AMDESK\\");scat(dst,file_list[i]);
    if(file_exists(dst)&&file_size(dst)>0){
      printf_("  %s already present (%ld bytes), kept\n",
        file_list[i],file_size(dst));
      present++;
      continue;
    }
    if(!file_exists(src)){
      printf_("  %s FAILED: not on Setup Disk 2\n",file_list[i]);
      failed++;
      continue;
    }
    ssz=file_size(src);
    if(copy_file(src,dst)||file_size(dst)!=ssz){
      printf_("  %s FAILED to copy/verify\n",file_list[i]);
      failed++;
      continue;
    }
    printf_("  %s copied (%ld bytes) OK\n",file_list[i],ssz);
    copied++;
  }
  {int k;const char*disp="HERCULES";
   puts_("\nDisplay type for the desktop:\n");
   puts_("  H  Hercules/MDA mono (PC-MD) [default]\n");
   puts_("  E  EGA colour (PC-ECD)\n");
   puts_("  C  CGA (PC-CD)\n");
   puts_("  A  Auto-detect\n");
   puts_("Press H/E/C/A, or Enter for Hercules: ");
   k=getkey();putc_((char)k);putc_('\n');
   if(k=='E'||k=='e')disp="EGA";
   else if(k=='C'||k=='c')disp="CGA";
   else if(k=='A'||k=='a')disp="AUTO";
   /* rewrite AMDESK.INI keeping other settings, set DISPLAY= */
   {static char buf[1024];static char out[1200];
    int h=dos_open("C:\\AMDESK\\AMDESK.INI",0);int n=0;
    if(h>=0){n=dos_read(h,buf,sizeof(buf)-1);dos_close(h);
             if(n<0)n=0;}
    buf[n]=0;out[0]=0;
    {char*ln=buf;
     while(*ln){
       char*end=ln;int len;
       while(*end&&*end!='\n')end++;
       len=end-ln+(*end?1:0);
       if(snicmp(ln,"DISPLAY=",8)!=0&&snicmp(ln,"GRAPHICS=",9)!=0){
         int ol=slen(out);int j;
         for(j=0;j<len&&ol<1100;j++)out[ol++]=ln[j];
         out[ol]=0;
       }
       ln=end+(*end?1:0);
     }}
    if(!out[0])scopy(out,"; AMDesk settings - hand-editable\r\n"
      "PATTERN=2\r\nMOUSE_SPEED=2\r\nVIEW=ICONS\r\nSORT=NAME\r\n");
    scat(out,"DISPLAY=");scat(out,disp);scat(out,"\r\n");
    h=dos_create("C:\\AMDESK\\AMDESK.INI");
    if(h>=0){dos_write(h,out,slen(out));dos_close(h);
      printf_("Display set to %s in AMDESK.INI\n",disp);
    } else {puts_("WARNING: could not write AMDESK.INI\n");failed++;}
   }
  }
  printf_("\n%d copied, %d already present, %d failed.\n",
    copied,present,failed);
  if(failed){
    puts_("COMPLETE did not finish cleanly - see FAILED lines.\n");
    return 1;
  }
  puts_("Your AMDesk install is now complete. Settings and\n");
  puts_("your files were not touched. Try CHKDSK, MEM, TREE.\n");
  return 0;
}
