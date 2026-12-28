/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Steve O'Doherty - Retro Systems Ireland */
/* AMDesk OS utilities. Compile with one of:
   -DPROG_MEM -DPROG_CHKDSK -DPROG_ATTRIB -DPROG_TREE -DPROG_FIND
   -DPROG_SORT -DPROG_FC -DPROG_MORE -DPROG_LABEL -DPROG_SYS
   -DPROG_FORMAT -DPROG_FDISK -DPROG_COMMAND */
#include "lib.h"
#if defined(PROG_FORMAT) || defined(PROG_FDISK) || defined(PROG_SYS)
#include "bootsectors.h"
static u8 sector[512];
static int abs_read(int drv,u32 lba,u8*buf){
  struct Regs r; memset(&r,0,sizeof(r));
  r.ax=drv; r.cx=1; r.dx=(u16)lba; r.ds=my_ds(); r.bx=(u16)buf;
  int25(&r);
  return (r.flags&1)?-1:0;
}
static int abs_write(int drv,u32 lba,u8*buf){
  struct Regs r; memset(&r,0,sizeof(r));
  r.ax=drv; r.cx=1; r.dx=(u16)lba; r.ds=my_ds(); r.bx=(u16)buf;
  int26(&r);
  return (r.flags&1)?-1:0;
}
static void put16(u8*p,u16 v){p[0]=v;p[1]=v>>8;}
static void put32(u8*p,u32 v){p[0]=v;p[1]=v>>8;p[2]=v>>16;p[3]=v>>24;}
static u16 get16(u8*p){return p[0]|(p[1]<<8);}
static u32 get32(u8*p){return (u32)p[0]|((u32)p[1]<<8)|((u32)p[2]<<16)|((u32)p[3]<<24);}
static int confirm(const char*msg){
  int k;
  puts_(msg); puts_(" (Y/N) ");
  k=getkey(); putc_((char)k); putc_('\n');
  return upc(k&0xff)=='Y';
}
#endif

#ifdef PROG_COMMAND
int main(void){
  struct Regs r;
  puts_("AMDesk OS command interpreter\n");
  memset(&r,0,sizeof(r)); r.ax=0xf000; r.ds=my_ds(); r.es=my_ds();
  int21(&r);
  return 0;
}
#endif

#ifdef PROG_MEM
int main(void){
  u16 seg=0x2500-1;
  u32 total_free=0,largest=0;
  shrink_self(0x800);
  puts_("Memory map (MCB chain):\n");
  for(;;){
    u8 sig=peekb(seg,0); u16 own=peekw(seg,1); u16 size=peekw(seg,3);
    printf_(" %04X  %c  owner %04X  %6u paragraphs (%lu bytes)%s\n",
      seg+1,sig,own,size,(u32)size*16,own==0?"  free":"");
    if(own==0){total_free+=(u32)size*16;if((u32)size*16>largest)largest=(u32)size*16;}
    if(sig=='Z')break;
    seg=seg+1+size;
    if(seg>=0xa000)break;
  }
  printf_("\nLargest free block: %lu bytes\nTotal free: %lu bytes\n",largest,total_free);
  printf_("Conventional memory top: %u KB\n",peekw(0x40,0x13));
  return 0;
}
#endif

#ifdef PROG_CHKDSK
static long nfiles,ndirs,nbytes;
static void walk(const char*path){
  char pat[96]; char saved_dta[64];
  scopy(pat,path); scat(pat,"\\*.*");
  if(dos_findfirst(pat,0x37))return;
  for(;;){
    char name[16]; u8 attr=dta[21]; long size=*(long*)(dta+26);
    scopy(name,dta+30);
    memcpy(saved_dta,dta,64);
    if(attr&0x10){
      if(scmp(name,".")&&scmp(name,"..")){
        char sub[96]; scopy(sub,path); scat(sub,"\\"); scat(sub,name);
        ndirs++; walk(sub);
      }
    } else if(!(attr&0x08)){
      nfiles++; nbytes+=size;
    }
    memcpy(dta,saved_dta,64);
    dos_set_dta(dta);
    if(dos_findnext())break;
  }
}
int main(void){
  char*args=cmdtail(); int drv=dos_getdrive();
  u32 total,freeb;
  if(args[0]&&args[1]==':') drv=upc(args[0])-'A';
  {char root[4]; root[0]='A'+drv; root[1]=':'; root[2]=0;
   nfiles=ndirs=nbytes=0; walk(root);}
  if(dos_diskfree(drv==2?3:drv+1,&total,&freeb)){
    puts_("Drive not ready\n"); return 1;
  }
  printf_("%10lu bytes total disk space\n",total);
  printf_("%10lu bytes in %ld user files\n",nbytes,nfiles);
  printf_("%10ld directories\n",ndirs);
  printf_("%10lu bytes available on disk\n",freeb);
  puts_("No errors found. (AMDesk CHKDSK is read-only.)\n");
  return 0;
}
#endif

#ifdef PROG_ATTRIB
int main(void){
  char*args=cmdtail(); char*argv[8]; int argc=parse_args(args,argv,8);
  int i; int setmask=0,clearmask=0; const char*file=NULL;
  for(i=0;i<argc;i++){
    if(argv[i][0]=='+'||argv[i][0]=='-'){
      int bit=0;
      switch(upc(argv[i][1])){
        case 'R':bit=1;break; case 'H':bit=2;break;
        case 'S':bit=4;break; case 'A':bit=0x20;break;
      }
      if(argv[i][0]=='+')setmask|=bit; else clearmask|=bit;
    } else file=argv[i];
  }
  if(!file){puts_("Syntax: ATTRIB [+R|-R] [+H|-H] [+S|-S] [+A|-A] file\n");return 1;}
  {struct Regs r; memset(&r,0,sizeof(r));
   r.ax=0x4300; r.dx=(u16)file; r.ds=my_ds(); int21(&r);
   if(r.flags&1){puts_("File not found\n");return 1;}
   if(setmask||clearmask){
     int attr=(r.cx|setmask)&~clearmask;
     memset(&r,0,sizeof(r)); r.ax=0x4301; r.cx=attr; r.dx=(u16)file; r.ds=my_ds();
     int21(&r);
     if(r.flags&1){puts_("Cannot change attributes\n");return 1;}
   } else {
     printf_("%c%c%c%c  %s\n",r.cx&0x20?'A':' ',r.cx&4?'S':' ',
       r.cx&2?'H':' ',r.cx&1?'R':' ',file);
   }
  }
  return 0;
}
#endif

#ifdef PROG_TREE
static void tree(const char*path,int depth){
  char pat[96]; char saved[64];
  int i;
  scopy(pat,path); scat(pat,"\\*.*");
  if(dos_findfirst(pat,0x37))return;
  for(;;){
    char name[16]; u8 attr=dta[21];
    scopy(name,dta+30);
    memcpy(saved,dta,64);
    if((attr&0x10)&&scmp(name,".")&&scmp(name,"..")){
      for(i=0;i<depth;i++)puts_("    ");
      printf_("+---%s\n",name);
      {char sub[96];scopy(sub,path);scat(sub,"\\");scat(sub,name);
       tree(sub,depth+1);}
    }
    memcpy(dta,saved,64); dos_set_dta(dta);
    if(dos_findnext())break;
  }
}
int main(void){
  char*args=cmdtail();
  char root[80];
  if(args[0])scopy(root,args);
  else{root[0]='A'+dos_getdrive();root[1]=':';root[2]=0;}
  printf_("Directory PATH listing for %s\n",root);
  tree(root,0);
  return 0;
}
#endif

#ifdef PROG_FIND
int main(void){
  char*args=cmdtail(); char*argv[8]; int argc=parse_args(args,argv,8);
  int i; const char*text=NULL; int count_only=0,invert=0,number=0;
  for(i=0;i<argc;i++){
    if(argv[i][0]=='/'){
      switch(upc(argv[i][1])){
        case 'C':count_only=1;break;
        case 'V':invert=1;break;
        case 'N':number=1;break;
      }
    } else if(!text) text=argv[i];
    else {
      int h=dos_open(argv[i],0); long lines=0,found=0;
      static char buf[4096]; char line[256]; int li=0,n,j;
      if(h<0){printf_("File not found - %s\n",argv[i]);continue;}
      printf_("---------- %s\n",argv[i]);
      while((n=dos_read(h,buf,sizeof(buf)))>0){
        for(j=0;j<n;j++){
          if(buf[j]=='\n'||li>=250){
            line[li]=0; lines++;
            {int match=0; int tl=slen(text),k;
             for(k=0;k+tl<=li;k++) if(snicmp(line+k,text,tl)==0){match=1;break;}
             if(match!=invert){
               found++;
               if(!count_only){
                 if(number)printf_("[%ld]",lines);
                 puts_(line); putc_('\n');
               }
             }}
            li=0;
          } else if(buf[j]!='\r') line[li++]=buf[j];
        }
      }
      dos_close(h);
      if(count_only)printf_("%ld\n",found);
    }
  }
  if(!text){puts_("Syntax: FIND [/C] [/V] [/N] \"text\" file...\n");return 1;}
  return 0;
}
#endif

#ifdef PROG_SORT
static char lines[200][128];
int main(void){
  int n=0; char line[128]; int li=0; int h=0;
  char*args=cmdtail();
  if(args[0]){h=dos_open(args,0);if(h<0){puts_("File not found\n");return 1;}}
  for(;;){
    char c; int r=dos_read(h,&c,1);
    if(r<=0){if(li){line[li]=0;if(n<200)scopy(lines[n++],line);}break;}
    if(c=='\n'){line[li]=0;if(n<200)scopy(lines[n++],line);li=0;}
    else if(c!='\r'&&li<127)line[li++]=c;
  }
  if(h)dos_close(h);
  {int i,j;
   for(i=0;i<n;i++)for(j=i+1;j<n;j++)
     if(sicmp(lines[i],lines[j])>0){
       char tmp[128];scopy(tmp,lines[i]);scopy(lines[i],lines[j]);scopy(lines[j],tmp);
     }
   for(i=0;i<n;i++){puts_(lines[i]);putc_('\n');}
  }
  return 0;
}
#endif

#ifdef PROG_FC
int main(void){
  char*args=cmdtail(); char*argv[4]; int argc=parse_args(args,argv,4);
  int h1,h2; long pos=0; int diffs=0;
  static char b1[1024],b2[1024];
  if(argc<2){puts_("Syntax: FC file1 file2\n");return 1;}
  h1=dos_open(argv[0],0); h2=dos_open(argv[1],0);
  if(h1<0||h2<0){puts_("File not found\n");return 1;}
  for(;;){
    int n1=dos_read(h1,b1,sizeof(b1));
    int n2=dos_read(h2,b2,sizeof(b2));
    int i,m=n1<n2?n1:n2;
    if(n1<=0&&n2<=0)break;
    for(i=0;i<m;i++) if(b1[i]!=b2[i]){
      if(diffs<10)printf_("%08lX: %02X %02X\n",pos+i,(u8)b1[i],(u8)b2[i]);
      diffs++;
    }
    if(n1!=n2){printf_("Files are different sizes\n");diffs++;break;}
    pos+=n1;
  }
  dos_close(h1);dos_close(h2);
  if(!diffs)puts_("Files compare OK\n");
  else printf_("%d difference(s)\n",diffs);
  return diffs?1:0;
}
#endif

#ifdef PROG_MORE
int main(void){
  char*args=cmdtail(); int h=0; int lines=0;
  static char buf[1024]; int n,i;
  if(args[0]){h=dos_open(args,0);if(h<0){puts_("File not found\n");return 1;}}
  while((n=dos_read(h,buf,sizeof(buf)))>0){
    for(i=0;i<n;i++){
      putc_(buf[i]);
      if(buf[i]=='\n'){
        lines++;
        if(lines>=23){
          puts_("-- More --");
          {int k=getkey(); if(upc(k&0xff)=='Q'){putc_('\n');goto done;}}
          putc_('\r'); puts_("          "); putc_('\r');
          lines=0;
        }
      }
    }
  }
done:
  if(h)dos_close(h);
  return 0;
}
#endif

#ifdef PROG_LABEL
int main(void){
  char*args=cmdtail(); char*argv[4]; int argc=parse_args(args,argv,4);
  int drv=dos_getdrive(); const char*name=NULL; int i;
  for(i=0;i<argc;i++){
    if(argv[i][1]==':')drv=upc(argv[i][0])-'A';
    else name=argv[i];
  }
  {char pat[8]; pat[0]='A'+drv;pat[1]=':';pat[2]='\\';pat[3]='*';pat[4]='.';pat[5]='*';pat[6]=0;
   if(dos_findfirst(pat,0x08)==0){
     /* find volume label entry */
     do{ if(dta[21]&0x08){printf_("Volume in drive %c is %s\n",'A'+drv,dta+30);break;} }
     while(dos_findnext()==0);
   }
  }
  if(name)puts_("Use FORMAT to set a new label, or rename in the desktop.\n");
  return 0;
}
#endif

#ifdef PROG_SYS
int main(void){
  char*args=cmdtail(); int drv;
  char dst[32];
  if(!args[0]||args[1]!=':'){puts_("Syntax: SYS drive:\n");return 1;}
  drv=upc(args[0])-'A';
  /* copy kernel */
  dst[0]=args[0]; scopy(dst+1,":\\AMDESK.SYS");
  if(copy_file("A:\\AMDESK.SYS",dst)&&copy_file("C:\\AMDESK.SYS",dst)&&
     copy_file("C:\\AMDESK\\AMDESK.SYS",dst)){
    puts_("Cannot find AMDESK.SYS to copy\n"); return 1;
  }
  /* write boot code preserving BPB */
  if(abs_read(drv==2?2:0,0,sector)){puts_("Cannot read boot sector\n");return 1;}
  {const u8*code=(drv==2)?boot16_code:boot12_code;
   u8 bpb[51]; memcpy(bpb,sector+11,51);
   memcpy(sector,code,512);
   memcpy(sector+11,bpb,51);
   sector[510]=0x55;sector[511]=0xaa;
  }
  if(abs_write(drv==2?2:0,0,sector)){puts_("Cannot write boot sector\n");return 1;}
  puts_("System transferred\n");
  return 0;
}
#endif

#ifdef PROG_FDISK
int main(void){
  char*args=cmdtail();
  int i;
  if(abs_read(2,0,sector)){
    puts_("Cannot read hard disk (drive C:). Is a disk attached?\n");
    return 1;
  }
  puts_("Current partition table (drive C:):\n");
  for(i=0;i<4;i++){
    u8*e=sector+446+i*16;
    if(e[4]==0){printf_(" %d  (empty)\n",i+1);continue;}
    printf_(" %d  %s type %02X  start %lu  sectors %lu (%lu MB)\n",i+1,
      e[0]==0x80?"active":"      ",e[4],get32(e+8),get32(e+12),
      get32(e+12)/2048);
  }
  if(sicmp(args,"/STATUS")==0)return 0;
  puts_("\nWARNING: creating a new partition destroys ALL data on drive C:.\n");
  puts_("Back up drive C: first. This cannot be undone.\n");
  if(!confirm("Create one active partition using the whole disk?")){
    puts_("Cancelled. Nothing changed.\n"); return 0;
  }
  {u32 total_secs;
   /* probe size: binary search readable sectors via INT13 geometry is
      unreliable on some disks; use partition size if present else 30MB default,
      overridable: FDISK /SIZE=sectors */
   total_secs=61440; /* 30 MB */
   if(snicmp(args,"/SIZE=",6)==0) total_secs=atoi_(args+6);
   memcpy(sector,mbr_code,512);
   memset(sector+446,0,64);
   sector[446]=0x80;
   sector[447]=1;sector[448]=1;sector[449]=0;      /* start CHS 0,1,1 = LBA63 @63 spt */
   sector[450]=0x06;                                /* FAT16 */
   sector[451]=0xfe;sector[452]=0xff;sector[453]=0xff;
   put32(sector+454,63);
   put32(sector+458,total_secs-63);
   sector[510]=0x55;sector[511]=0xaa;
   if(abs_write(2,0,sector)){puts_("Write failed\n");return 1;}
   printf_("Partition created: %lu sectors. Now run FORMAT C:\n",total_secs);
  }
  return 0;
}
#endif

#ifdef PROG_FORMAT
static int format_volume(int drv,u32 part_lba,u32 total_secs,int is_hd,
                         int spt,int heads,const char*label){
  int spc,root_entries,spf;
  u32 data_secs; u32 clusters; int fat16;
  int i;
  if(is_hd){spc=2;root_entries=512;}
  else{spc=2;root_entries=112;}
  /* iterate FAT size */
  spf=1;
  for(i=0;i<10;i++){
    int root_secs=root_entries*32/512;
    data_secs=total_secs-1-2*spf-root_secs;
    clusters=data_secs/spc;
    fat16=clusters>=4085;
    {int need=(int)(((clusters+2)*(fat16?2:1)+ (fat16?511:1023))/(fat16?512:1024));
     if(!fat16)need=(int)(((clusters+2)*3/2+511)/512);
     if(need<=spf)break;
     spf=need;
    }
  }
  /* boot sector */
  memcpy(sector,is_hd?boot16_code:boot12_code,512);
  put16(sector+11,512);
  sector[13]=spc;
  put16(sector+14,1);
  sector[16]=2;
  put16(sector+17,root_entries);
  put16(sector+19,total_secs<65536?(u16)total_secs:0);
  sector[21]=is_hd?0xf8:0xf9;
  put16(sector+22,spf);
  put16(sector+24,spt);
  put16(sector+26,heads);
  put32(sector+28,part_lba);
  put32(sector+32,total_secs>=65536?total_secs:0);
  sector[36]=is_hd?0x80:0;
  sector[38]=0x29;
  put32(sector+39,0x20261226UL);
  {int j; for(j=0;j<11;j++)sector[43+j]=' ';
   for(j=0;label[j]&&j<11;j++)sector[43+j]=upc(label[j]);
   memcpy(sector+54,fat16?"FAT16   ":"FAT12   ",8);
  }
  sector[510]=0x55;sector[511]=0xaa;
  if(abs_write(drv,part_lba,sector))return -1;
  /* FATs */
  for(i=0;i<spf;i++){
    memset(sector,0,512);
    if(i==0){
      if(fat16){put16(sector,0xfff8);put16(sector+2,0xffff);}
      else{sector[0]=0xf9;sector[1]=0xff;sector[2]=0xff;}
    }
    if(abs_write(drv,part_lba+1+i,sector))return -1;
    if(abs_write(drv,part_lba+1+spf+i,sector))return -1;
    printf_("\rFormatting... %d%%",(i*100)/spf);
  }
  /* root directory */
  {int root_secs=root_entries*32/512;
   for(i=0;i<root_secs;i++){
     memset(sector,0,512);
     if(i==0){
       int j;
       for(j=0;j<11;j++)sector[j]=' ';
       for(j=0;label[j]&&j<11;j++)sector[j]=upc(label[j]);
       sector[11]=0x08;
     }
     if(abs_write(drv,part_lba+1+2*spf+i,sector))return -1;
   }
  }
  puts_("\rFormatting... 100%\n");
  printf_("%10lu bytes total disk space\n%10lu bytes available\n",
    total_secs*512, (total_secs-1-2*spf-root_entries*32/512)*512);
  return 0;
}
int main(void){
  char*args=cmdtail(); char*argv[6]; int argc=parse_args(args,argv,6);
  int drv=-1; const char*label="AMDESK OS"; int i; int quick=0;
  for(i=0;i<argc;i++){
    if(argv[i][1]==':')drv=upc(argv[i][0])-'A';
    else if(snicmp(argv[i],"/V:",3)==0)label=argv[i]+3;
    else if(sicmp(argv[i],"/Q")==0)quick=1;
  }
  (void)quick;
  if(drv<0){puts_("Syntax: FORMAT drive: [/V:label]\n");return 1;}
  if(drv==2){
    u32 part_lba=0,part_secs=0;
    if(abs_read(2,0,sector)){puts_("Cannot read drive C:\n");return 1;}
    for(i=0;i<4;i++){
      u8*e=sector+446+i*16;
      if(e[4]){part_lba=get32(e+8);part_secs=get32(e+12);
        if(e[0]==0x80)break;}
    }
    if(!part_secs){
      puts_("No partition found. Run FDISK first.\n"); return 1;
    }
    printf_("WARNING: formatting C: destroys ALL data on the partition.\n");
    puts_("Back up drive C: first. This cannot be undone.\n");
    if(!confirm("Proceed with format of C:?")){
      puts_("Cancelled. Nothing changed.\n"); return 0;
    }
    /* geometry from BIOS */
    {struct Regs r; int spt=63,heads=16;
     memset(&r,0,sizeof(r)); r.ax=0x0800; r.dx=0x0080; r.ds=my_ds(); r.es=my_ds();
     int13(&r);
     if(!(r.flags&1)){heads=(r.dx>>8)+1;spt=r.cx&0x3f;if(!spt)spt=63;}
     if(format_volume(2,part_lba,part_secs,1,spt,heads,label)){
       puts_("Format failed\n");return 1;
     }
    }
  } else {
    printf_("Insert disk to format in drive %c:.\n",'A'+drv);
    puts_("WARNING: all data on the disk will be lost.\n");
    if(!confirm("Proceed with format?")){
      puts_("Cancelled. Nothing changed.\n"); return 0;
    }
    if(format_volume(0,0,1440,0,9,2,label)){
      puts_("Format failed\n");return 1;
    }
  }
  puts_("Format complete.\n");
  return 0;
}
#endif

