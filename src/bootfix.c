/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Steve O'Doherty - Retro Systems Ireland */
/* AMDesk OS BOOTFIX: inspect and (only on typed YES) repair the
   hard-disk boot chain MBR -> VBR -> AMDESK.SYS, run from the
   setup floppy disk. Never formats, never touches files: repair
   rewrites MBR code (partition table preserved, CHS/active
   corrected), VBR code (BPB preserved, geometry/hidden corrected
   to the BIOS INT 13h AH=08h geometry), and verifies the kernel
   file entry and cluster chain. */
#include "lib.h"
#include "bootsectors.h"
static u8 sec[512],sec2[512];
static int g_heads=16,g_spt=63,g_cyls=0;
static u16 rd16(u8*p){return p[0]|(p[1]<<8);}
static u32 rd32(u8*p){return (u32)p[0]|((u32)p[1]<<8)|((u32)p[2]<<16)|((u32)p[3]<<24);}
static void put16(u8*p,u16 v){p[0]=v;p[1]=v>>8;}
static void put32(u8*p,u32 v){p[0]=v;p[1]=v>>8;p[2]=v>>16;p[3]=v>>24;}
static int raw(int write,u32 lba,u8*buf){
  struct Regs r;int tries;
  u16 cyl=(u16)(lba/((u32)g_heads*g_spt));
  int head=(int)((lba/g_spt)%g_heads);
  int s=(int)(lba%g_spt)+1;
  for(tries=0;tries<4;tries++){
    memset(&r,0,sizeof(r));
    r.ax=write?0x0301:0x0201;
    r.cx=(u16)((cyl<<8)|((cyl>>2)&0xc0)|s);
    r.dx=((u16)head<<8)|0x80;
    r.es=my_ds();r.bx=(u16)buf;r.ds=my_ds();
    int13(&r);
    if(!(r.flags&1))return 0;
    memset(&r,0,sizeof(r));r.ax=0;r.dx=0x80;r.ds=my_ds();r.es=my_ds();
    int13(&r);
  }
  return -1;
}
static void chs_bytes(u8*e,u32 lba){
  u32 cyl=lba/((u32)g_heads*g_spt);
  int head=(int)((lba/g_spt)%g_heads);
  int s=(int)(lba%g_spt)+1;
  if(cyl>1023){cyl=1023;head=g_heads-1;s=g_spt;}
  e[0]=(u8)head;
  e[1]=(u8)(s|((cyl>>2)&0xc0));
  e[2]=(u8)cyl;
}
int main(void){
  struct Regs r;int i,part=-1;
  u32 part_lba=0,part_secs=0;
  shrink_self(0x1000);
  puts_("AMDesk 1.0 BOOTFIX by Steve O'Doherty - Retro Systems Ireland (C) 2026\n");
  puts_("Inspects C: boot chain. Repair only if you type YES.\n");
  puts_("Never formats, never touches your files.\n\n");
  memset(&r,0,sizeof(r));r.ax=0x0800;r.dx=0x0080;
  r.ds=my_ds();r.es=my_ds();int13(&r);
  if(r.flags&1){puts_("ERROR: BIOS reports no hard disk (INT13 AH=08 failed).\n");return 1;}
  g_heads=(r.dx>>8)+1;g_spt=r.cx&0x3f;
  g_cyls=((r.cx>>8)|((r.cx&0xc0)<<2))+1;
  if(!g_spt)g_spt=63;if(!g_heads)g_heads=16;
  printf_("BIOS geometry: %d cyls, %d heads, %d sectors/track\n",
    g_cyls,g_heads,g_spt);
  printf_("BIOS capacity: %lu sectors\n",
    (u32)g_cyls*g_heads*g_spt);
  if(raw(0,0,sec)){puts_("ERROR: cannot read MBR (LBA 0).\n");return 1;}
  printf_("MBR signature: %02X %02X %s\n",sec[510],sec[511],
    (sec[510]==0x55&&sec[511]==0xaa)?"OK":"BAD - not bootable");
  for(i=0;i<4;i++){
    u8*e=sec+446+i*16;
    if(e[4]==0)continue;
    printf_("Partition %d: boot=%02X type=%02X CHS=%d/%d/%d LBA=%lu size=%lu\n",
      i+1,e[0],e[4],e[3]|((e[2]&0xc0)<<2),e[1],e[2]&0x3f,
      rd32(e+8),rd32(e+12));
    if(part<0||e[0]==0x80){part=i;part_lba=rd32(e+8);part_secs=rd32(e+12);}
  }
  if(part<0){puts_("ERROR: no partition found. BOOTFIX cannot repair this;\nreinstall (back up first) or report this screen.\n");return 1;}
  {u8*e=sec+446+part*16;
   u32 want_lba=part_lba;
   int ch=(int)((want_lba/g_spt)%g_heads);
   int cs=(int)(want_lba%g_spt)+1;
   u32 cc=want_lba/((u32)g_heads*g_spt);
   printf_("Active partition CHS should be cyl %lu head %d sector %d\n",
     cc,ch,cs);
   if(e[0]!=0x80)puts_("WARNING: partition is not marked active (80h).\n");
   if(e[1]!=ch||(e[2]&0x3f)!=cs||(e[3]|((e[2]&0xc0)<<2))!=cc)
     puts_("WARNING: partition CHS start does not match its LBA\nunder BIOS geometry - MBR may load the wrong sector.\n");
  }
  if(raw(0,part_lba,sec2)){
    printf_("ERROR: cannot read VBR at LBA %lu via BIOS geometry.\n",part_lba);
    return 1;
  }
  printf_("VBR signature: %02X %02X %s\n",sec2[510],sec2[511],
    (sec2[510]==0x55&&sec2[511]==0xaa)?"OK":"BAD");
  printf_("VBR BPB: %d bytes/sec, %d sec/clus, %d FATs, %d root entries,\n",
    rd16(sec2+11),sec2[13],sec2[16],rd16(sec2+17));
  printf_("  %d sec/FAT, BPB geometry %d heads %d spt, hidden %lu\n",
    rd16(sec2+22),rd16(sec2+26),rd16(sec2+24),rd32(sec2+28));
  if(rd16(sec2+26)!=g_heads||rd16(sec2+24)!=g_spt)
    puts_("WARNING: BPB geometry differs from BIOS geometry.\n");
  if(rd32(sec2+28)!=part_lba)
    puts_("WARNING: BPB hidden sectors != partition LBA.\n");
  /* kernel file in root directory */
  {int spf=rd16(sec2+22),nfats=sec2[16],rootent=rd16(sec2+17);
   int spc=sec2[13];
   u32 root_lba=part_lba+rd16(sec2+14)+(u32)nfats*spf;
   u32 data_lba=root_lba+(rootent*32)/512;
   int found=0;u16 clus=0;u32 ksize=0;u32 rl;
   for(rl=0;rl<(u32)(rootent*32)/512&&!found;rl++){
     if(raw(0,root_lba+rl,sec))break;
     for(i=0;i<16;i++){
       u8*e=sec+i*32;
       if(e[0]==0)break;
       if(memcmp(e,"AMDESK  SYS",11)==0){
         found=1;clus=rd16(e+26);ksize=rd32(e+28);
         printf_("AMDESK.SYS found: cluster %u, %lu bytes, attr %02X\n",
           clus,ksize,e[11]);
       }
     }
   }
   if(!found)puts_("WARNING: AMDESK.SYS not found in C:\\ root directory.\n");
   else{
     /* walk FAT16 chain */
     u32 fat_lba=part_lba+rd16(sec2+14);
     u16 c=clus;int n=0;
     while(c>=2&&c<0xfff8&&n<200){
       u32 off=(u32)c*2;
       if(raw(0,fat_lba+off/512,sec))break;
       c=rd16(sec+(off%512));n++;
     }
     printf_("Kernel cluster chain: %d clusters (%lu bytes capacity)\n",
       n,(u32)n*spc*512);
     if((u32)n*spc*512<ksize)
       puts_("WARNING: kernel chain shorter than file size.\n");
     if(raw(0,data_lba+(u32)(clus-2)*spc,sec)==0)
       printf_("Kernel first bytes: %02X %02X %02X %02X\n",
         sec[0],sec[1],sec[2],sec[3]);
   }
  }
  puts_("\nRepair rewrites MBR+VBR boot code and corrects\n");
  puts_("active flag, partition CHS and BPB geometry/hidden.\n");
  puts_("Files and partition contents are not touched.\n");
  puts_("Type YES and Enter to repair, Enter alone to exit: ");
  {char input[16];int li=0,k;
   for(;;){
     k=getkey();
     if((k&0xff)==13){putc_('\n');break;}
     if((k&0xff)==8&&li>0){li--;puts_("\b \b");continue;}
     if((k&0xff)>=32&&li<15){input[li++]=(char)k;putc_((char)k);}
   }
   input[li]=0;
   if(scmp(input,"YES")!=0){puts_("No repair done.\n");return 0;}
  }
  /* repair MBR: code only, partition table preserved+corrected */
  if(raw(0,0,sec)){puts_("ERROR re-reading MBR\n");return 1;}
  memcpy(sec,mbr_code,446);
  {u8*e=sec+446+part*16;
   e[0]=0x80;
   chs_bytes(e+1,part_lba);
   if(e[4]==0)e[4]=0x06;
   chs_bytes(e+5,part_lba+part_secs-1);
   put32(e+8,part_lba);put32(e+12,part_secs);
  }
  sec[510]=0x55;sec[511]=0xaa;
  if(raw(1,0,sec)){puts_("ERROR writing MBR\n");return 1;}
  puts_("MBR rewritten and partition corrected.\n");
  /* repair VBR: code only, BPB preserved+corrected */
  if(raw(0,part_lba,sec)){puts_("ERROR re-reading VBR\n");return 1;}
  memcpy(sec2,sec,512);
  memcpy(sec,boot16_code,512);
  memcpy(sec+11,sec2+11,51); /* keep BPB 11..61 */
  put16(sec+24,g_spt);put16(sec+26,g_heads);put32(sec+28,part_lba);
  sec[510]=0x55;sec[511]=0xaa;
  if(raw(1,part_lba,sec)){puts_("ERROR writing VBR\n");return 1;}
  puts_("VBR rewritten, BPB geometry/hidden corrected.\n");
  /* verify */
  if(raw(0,0,sec)||sec[510]!=0x55||sec[511]!=0xaa){
    puts_("VERIFY FAILED: MBR signature\n");return 1;}
  if(raw(0,part_lba,sec)||sec[510]!=0x55||sec[511]!=0xaa){
    puts_("VERIFY FAILED: VBR signature\n");return 1;}
  puts_("Boot chain verified. Remove the setup disk and reboot;\n");
  puts_("you should see: AMDesk MBR / AMDesk... / kernel banner.\n");
  return 0;
}
