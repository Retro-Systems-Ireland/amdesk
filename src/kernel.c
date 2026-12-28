/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Steve O'Doherty - Retro Systems Ireland
 * AMDos 1.0 kernel + shell (AMDesk 1.0 desktop). Clean-room DOS-compatible system for
 * 8086 machines (Amstrad PC1640 target). No 286+ code: built wcc -0.
 */
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned long u32;
typedef signed char s8;
typedef short s16;
typedef long s32;

#define NULL ((void*)0)
extern u16 kernel_ds;
#define KERNEL_SEG kernel_ds
#define MEM_START_PARA 0x2500

struct Regs { u16 ax,bx,cx,dx,si,di,bp,ds,es,flags; };
extern u8 boot_drive;
extern void _cdecl bios_int(int n, struct Regs *r);
extern void _cdecl exec_jump(u16 psp,u16 cs,u16 ip,u16 ss,u16 sp,u16 ax);
extern void _cdecl terminate_to_kernel(void);

u8 inp(u16 p);
#pragma aux inp = "in al,dx" parm [dx] value [al] modify exact [al];
void outp(u16 p,u8 v);
#pragma aux outp = "out dx,al" parm [dx] [al] modify exact [];
void cli(void);
#pragma aux cli = "cli" modify exact [];
void sti(void);
#pragma aux sti = "sti" modify exact [];

/* ---------- small library ---------- */
int slen(const char*s){int n=0;while(s[n])n++;return n;}
void scopy(char*d,const char*s){while(*s)*d++=*s++;*d=0;}
void scat(char*d,const char*s){while(*d)d++;scopy(d,s);}
int scmp(const char*a,const char*b){while(*a&&*a==*b){a++;b++;}return (u8)*a-(u8)*b;}
char upc(char c){return (c>='a'&&c<='z')?c-32:c;}
int sicmp(const char*a,const char*b){while(*a&&upc(*a)==upc(*b)){a++;b++;}return upc(*a)-upc(*b);}
int snicmp(const char*a,const char*b,int n){int i;for(i=0;i<n;i++){if(upc(a[i])!=upc(b[i]))return upc(a[i])-upc(b[i]);if(!a[i])return 0;}return 0;}
void *memcpy(void*d,const void*s,unsigned n){u8*dd=d;const u8*ss=s;while(n--)*dd++=*ss++;return d;}
void *memset(void*d,int v,unsigned n){u8*dd=d;while(n--)*dd++=(u8)v;return d;}
int memcmp(const void*a,const void*b,unsigned n){const u8*x=a,*y=b;while(n--){if(*x!=*y)return *x-*y;x++;y++;}return 0;}
char *strchr_(const char*s,char c){while(*s){if(*s==c)return (char*)s;s++;}return NULL;}
int atoi_(const char*s){int v=0,neg=0;while(*s==' ')s++;if(*s=='-'){neg=1;s++;}while(*s>='0'&&*s<='9')v=v*10+(*s++-'0');return neg?-v:v;}
u8 peekb(u16 seg,u16 off){u8 __far*p=(u8 __far*)(((u32)seg<<16)|off);return *p;}
void pokeb(u16 seg,u16 off,u8 v){u8 __far*p=(u8 __far*)(((u32)seg<<16)|off);*p=v;}
u16 peekw(u16 seg,u16 off){u16 __far*p=(u16 __far*)(((u32)seg<<16)|off);return *p;}
void pokew(u16 seg,u16 off,u16 v){u16 __far*p=(u16 __far*)(((u32)seg<<16)|off);*p=v;}
void far_memcpy(u16 dseg,u16 doff,u16 sseg,u16 soff,u16 n){
  u8 __far*d=(u8 __far*)(((u32)dseg<<16)|doff);
  u8 __far*s=(u8 __far*)(((u32)sseg<<16)|soff);
  while(n--)*d++=*s++;
}
void far_memset(u16 seg,u16 off,u8 v,u16 n){
  u8 __far*d=(u8 __far*)(((u32)seg<<16)|off);
  while(n--)*d++=v;
}
int far_strlen(u16 seg,u16 off){int n=0;while(peekb(seg,off+n))n++;return n;}

/* ---------- console ---------- */
static int stdout_handle=-1;   /* >=0: shell output redirected to handle */
static int stdin_handle=-1;
static int echo_on=1;
static int break_flag=0;
void con_raw_putc(char c);
int handle_write(int h,const char*buf,int n);
int handle_read(int h,char*buf,int n);
int handle_write_far(int h,u16 seg,u16 off,int n);
int handle_read_far(int h,u16 seg,u16 off,int n);
int exec_program(const char*path,const char*tail);
void shell_run(void);
int run_command_line(char*line);
char *env_get(const char*name);
int env_set(const char*name,const char*val);

void bios_tty(char c){
  struct Regs r; memset(&r,0,sizeof(r));
  r.ax=0x0e00|(u8)c; r.bx=0x0007; bios_int(0x10,&r);
}
void con_raw_putc(char c){
  if(c=='\n') bios_tty('\r');
  bios_tty(c);
}
void kputc(char c){
  if(stdout_handle>=0){ char b=c; handle_write(stdout_handle,&b,1); }
  else con_raw_putc(c);
}
void kputs(const char*s){ while(*s) kputc(*s++); }
static void kputnum(u32 v,int base,int width,char pad,int upper){
  char tmp[12]; int i=0;
  if(v==0) tmp[i++]='0';
  while(v){ int d=(int)(v%(u32)base); tmp[i++]=(char)(d<10?'0'+d:(upper?'A':'a')+d-10); v/=(u32)base; }
  while(width>i){ kputc(pad); width--; }
  while(i>0) kputc(tmp[--i]);
}
void kprintf(const char*fmt,...){
  u16 *ap=(u16*)((char*)&fmt+2);
  const char*p=fmt;
  while(*p){
    if(*p!='%'){ kputc(*p++); continue; }
    p++;
    { int width=0; char pad=' '; int lng=0; int left=0;
      if(*p=='-'){left=1;p++;}
      if(*p=='0'){pad='0';p++;}
      while(*p>='0'&&*p<='9'){width=width*10+(*p-'0');p++;}
      if(*p=='l'){lng=1;p++;}
      if(*p=='s'){ const char*s=(const char*)*ap++; int l=slen(s);
        if(!left) while(width>l){kputc(' ');width--;}
        kputs(s);
        if(left) while(width>l){kputc(' ');width--;} }
      else if(*p=='c'){ kputc((char)*ap++); }
      else if(*p=='d'||*p=='i'){ s32 v; if(lng){v=*(s32*)ap;ap+=2;}else v=(s16)*ap++;
        if(v<0){kputc('-');v=-v;if(width)width--;} kputnum((u32)v,10,width,pad,0); }
      else if(*p=='u'){ u32 v; if(lng){v=*(u32*)ap;ap+=2;}else v=*ap++; kputnum(v,10,width,pad,0); }
      else if(*p=='x'||*p=='X'){ u32 v; if(lng){v=*(u32*)ap;ap+=2;}else v=*ap++; kputnum(v,16,width,pad,*p=='X'); }
      else if(*p=='%'){ kputc('%'); }
      else if(*p){ kputc(*p); }
      if(*p)p++;
    }
  }
}
int bios_key_ready(void){
  struct Regs r; memset(&r,0,sizeof(r)); r.ax=0x0100; bios_int(0x16,&r);
  return !(r.flags&0x40);
}
int bios_getkey(void){ /* returns scan<<8|ascii */
  struct Regs r; memset(&r,0,sizeof(r)); r.ax=0; bios_int(0x16,&r);
  return r.ax;
}
void beep(void){
  outp(0x43,0xb6); outp(0x42,0x7a); outp(0x42,0x05);
  outp(0x61,inp(0x61)|3);
  { volatile int i; for(i=0;i<8000;i++); }
  outp(0x61,inp(0x61)&~3);
}

/* ---------- date/time via CMOS RTC ---------- */
static int bcd2bin(int v){ return (v>>4)*10+(v&15); }
static int cmos_read(int reg){ outp(0x70,reg); return inp(0x71); }
void get_datetime(int*yr,int*mo,int*dy,int*hh,int*mm,int*ss){
  int tries=0;
  while((cmos_read(0x0a)&0x80)&&tries++<10000);
  *ss=bcd2bin(cmos_read(0)); *mm=bcd2bin(cmos_read(2)); *hh=bcd2bin(cmos_read(4));
  *dy=bcd2bin(cmos_read(7)); *mo=bcd2bin(cmos_read(8));
  {int yy=bcd2bin(cmos_read(9)); int cent=bcd2bin(cmos_read(0x32));
   /* PC1640-era RTCs have no reliable century register: a year
      byte of 80 is 1980, not 2080. Use century reg only if sane. */
   if(cent==19||cent==20)*yr=cent*100+yy;
   else *yr=(yy>=80?1900:2000)+yy;}
  if(*yr<2020||*yr>2099)*yr=2026;
  if(*mo<1||*mo>12)*mo=1; if(*dy<1||*dy>31)*dy=1;
}
static int bin2bcd(int v){ return ((v/10)<<4)|(v%10); }
void set_date(int yr,int mo,int dy){
  outp(0x70,7);outp(0x71,bin2bcd(dy));
  outp(0x70,8);outp(0x71,bin2bcd(mo));
  outp(0x70,9);outp(0x71,bin2bcd(yr%100));
  outp(0x70,0x32);outp(0x71,bin2bcd(yr/100));
}
void set_time(int hh,int mm,int ss){
  outp(0x70,0);outp(0x71,bin2bcd(ss));
  outp(0x70,2);outp(0x71,bin2bcd(mm));
  outp(0x70,4);outp(0x71,bin2bcd(hh));
}
u16 dos_date(void){int y,mo,d,h,mi,s;get_datetime(&y,&mo,&d,&h,&mi,&s);
  return (u16)(((y-1980)<<9)|(mo<<5)|d);}
u16 dos_time(void){int y,mo,d,h,mi,s;get_datetime(&y,&mo,&d,&h,&mi,&s);
  return (u16)((h<<11)|(mi<<5)|(s/2));}
int day_of_week(int y,int m,int d){
  static int t[]={0,3,2,5,0,3,5,1,4,6,2,4};
  if(m<3)y--; return (y+y/4-y/100+y/400+t[m-1]+d)%7;
}

/* ---------- disk layer (BIOS INT 13h, CHS) ---------- */
struct Drive {
  int present; int is_hd; u8 bios_drive;
  u16 bps; u8 spc; u16 reserved; u8 nfats; u16 root_entries;
  u32 total_secs; u16 spf; u16 spt; u16 heads; u32 hidden;
  int fat16; u32 fat_lba; u32 root_lba; u16 root_secs; u32 data_lba;
  u32 clusters; u16 curdir_cluster; char curdir[64];
  char label[12]; u32 serial; int dirty_media;
};
static struct Drive drives[2]; /* 0=A: 1=C: */
static int cur_drive=0;
static u8 sector_buf[512];
static u8 fat_buf[512];
static u32 fat_buf_lba=0xffffffffUL; static int fat_buf_drive=-1;
static u8 dir_buf[512];
static u32 dir_buf_lba=0xffffffffUL; static int dir_buf_drive=-1;

static int bios_disk(int ah,u8 drv,u16 cyl,u8 head,u8 sec,u8 count,u16 seg,u16 off){
  struct Regs r; int tries;
  int maxtries=(drv<0x80)?2:4; /* floppy: bounded, no long hang */
  for(tries=0;tries<maxtries;tries++){
    memset(&r,0,sizeof(r));
    r.ax=((u16)ah<<8)|count;
    r.cx=(u16)((cyl<<8)|((cyl>>2)&0xc0)|sec);
    r.dx=((u16)head<<8)|drv;
    r.es=seg; r.bx=off;
    bios_int(0x13,&r);
    if(!(r.flags&1)) return 0;
    memset(&r,0,sizeof(r)); r.ax=0; r.dx=drv; bios_int(0x13,&r);
  }
  return -1;
}
static int lba_chs(struct Drive*d,u32 lba,u16*cyl,u8*head,u8*sec){
  u32 t;
  if(d->spt==0||d->heads==0) return -1;
  *sec=(u8)(lba%d->spt)+1;
  t=lba/d->spt;
  *head=(u8)(t%d->heads);
  *cyl=(u16)(t/d->heads);
  return 0;
}
int disk_read(int drv,u32 lba,u16 seg,u16 off){
  struct Drive*d=&drives[drv]; u16 cyl; u8 head,sec;
  if(!d->present) return -1;
  if(lba_chs(d,lba,&cyl,&head,&sec)) return -1;
  return bios_disk(2,d->bios_drive,cyl,head,sec,1,seg,off);
}
int disk_write(int drv,u32 lba,u16 seg,u16 off){
  struct Drive*d=&drives[drv]; u16 cyl; u8 head,sec;
  if(!d->present) return -1;
  if(lba_chs(d,lba,&cyl,&head,&sec)) return -1;
  return bios_disk(3,d->bios_drive,cyl,head,sec,1,seg,off);
}
static u16 rd16(u8*p){ return p[0]|(p[1]<<8); }
static u32 rd32(u8*p){ return (u32)p[0]|((u32)p[1]<<8)|((u32)p[2]<<16)|((u32)p[3]<<24); }

int drive_mount(int drv){
  struct Drive*d=&drives[drv];
  u8 bpb[512]; u32 part_lba=0;
  d->present=0;
  if(drv==0){ d->bios_drive=0; d->is_hd=0; }
  else { d->bios_drive=0x80; d->is_hd=1; }
  /* geometry defaults, refined below */
  if(drv==0){ d->spt=9; d->heads=2; }
  else {
    struct Regs r; memset(&r,0,sizeof(r));
    r.ax=0x0800; r.dx=0x0080; bios_int(0x13,&r);
    if(r.flags&1) return -1;
    d->heads=(r.dx>>8)+1;
    d->spt=r.cx&0x3f;
    if(d->spt==0)d->spt=17;
    if(d->heads==0)d->heads=4;
  }
  d->present=1; /* provisional for disk_read */
  if(disk_read(drv,0,KERNEL_SEG,(u16)(u32)bpb)){
    /* try 1.44M geometry for floppy */
    if(drv==0){ d->spt=18; if(disk_read(drv,0,KERNEL_SEG,(u16)(u32)bpb)){d->present=0;return -1;} }
    else { d->present=0; return -1; }
  }
  if(d->is_hd && bpb[510]==0x55 && bpb[511]==0xaa &&
     (bpb[446+4]!=0) && rd16(bpb+11)!=512){
    /* MBR: find active/first partition */
    int i; part_lba=0;
    for(i=0;i<4;i++){
      u8*e=bpb+446+i*16;
      if(e[4]!=0){ part_lba=rd32(e+8); if(e[0]==0x80) break; }
    }
    if(part_lba==0){ d->present=0; return -1; }
    if(disk_read(drv,part_lba,KERNEL_SEG,(u16)(u32)bpb)){ d->present=0; return -1; }
  } else if(d->is_hd && bpb[446+4]!=0 && bpb[510]==0x55 &&
            !(bpb[0]==0xeb||bpb[0]==0xe9)){
    int i; part_lba=0;
    for(i=0;i<4;i++){ u8*e=bpb+446+i*16;
      if(e[4]!=0){ part_lba=rd32(e+8); if(e[0]==0x80) break; } }
    if(part_lba && disk_read(drv,part_lba,KERNEL_SEG,(u16)(u32)bpb)){d->present=0;return -1;}
  }
  if(rd16(bpb+11)!=512){ d->present=0; return -1; }
  d->bps=512; d->spc=bpb[13]; d->reserved=rd16(bpb+14); d->nfats=bpb[16];
  d->root_entries=rd16(bpb+17);
  d->total_secs=rd16(bpb+19); if(!d->total_secs)d->total_secs=rd32(bpb+32);
  d->spf=rd16(bpb+22);
  if(!d->is_hd){
    if(rd16(bpb+24)) d->spt=rd16(bpb+24);
    if(rd16(bpb+26)) d->heads=rd16(bpb+26);
  } /* HD: keep BIOS INT13 AH08 geometry for CHS translation */
  d->hidden=rd32(bpb+28);
  if(d->is_hd && part_lba && d->hidden==0) d->hidden=part_lba;
  if(d->spc==0||d->spf==0||d->root_entries==0){ d->present=0; return -1; }
  /* BPB sanity: a corrupt/foreign boot sector must not send
     directory or FAT walks off into huge loops. */
  if(d->spc>128||(d->spc&(d->spc-1))||d->nfats<1||d->nfats>2||
     d->root_entries>1024||d->spf>256||d->spt==0||d->spt>63||
     d->heads==0||d->heads>255||d->total_secs==0){
    d->present=0; return -1; }
  d->fat_lba=d->hidden+d->reserved;
  d->root_lba=d->fat_lba+(u32)d->nfats*d->spf;
  d->root_secs=(u16)((d->root_entries*32)/512);
  d->data_lba=d->root_lba+d->root_secs;
  if(d->data_lba-d->hidden>=d->total_secs){ d->present=0; return -1; }
  d->clusters=(d->total_secs-(d->data_lba-d->hidden))/d->spc;
  if(d->clusters<1||d->clusters>65525UL){ d->present=0; return -1; }
  d->fat16=(d->clusters>=4085);
  memcpy(d->label,bpb+43,11); d->label[11]=0;
  d->serial=rd32(bpb+39);
  d->curdir_cluster=0; scopy(d->curdir,"\\");
  if(fat_buf_drive==drv) fat_buf_lba=0xffffffffUL;
  if(dir_buf_drive==drv) dir_buf_lba=0xffffffffUL;
  return 0;
}
void drive_check_media(int drv){
  /* floppy: remount if serial changed */
  if(drv!=0) return;
  { struct Drive save; u32 old=drives[0].serial; int was=drives[0].present;
    char cur[64]; u16 cc=drives[0].curdir_cluster;
    scopy(cur,drives[0].curdir);
    save=drives[0];
    if(drive_mount(0)==0){
      if(was && drives[0].serial==old){
        scopy(drives[0].curdir,cur); drives[0].curdir_cluster=cc;
      }
    } else {
      drives[0]=save; drives[0].present=0;
    }
  }
}

/* ---------- FAT filesystem ---------- */
static int fat_sector(int drv,u32 lba,int write){
  if(fat_buf_drive==drv && fat_buf_lba==lba){
    if(write) return disk_write(drv,lba,KERNEL_SEG,(u16)(u32)fat_buf);
    return 0;
  }
  if(disk_read(drv,lba,KERNEL_SEG,(u16)(u32)fat_buf)) return -1;
  fat_buf_drive=drv; fat_buf_lba=lba;
  if(write) return disk_write(drv,lba,KERNEL_SEG,(u16)(u32)fat_buf);
  return 0;
}
static u16 fat_get(int drv,u16 cluster){
  struct Drive*d=&drives[drv]; u32 off; u32 lba; u16 o;
  if(d->fat16){ off=(u32)cluster*2; }
  else { off=(u32)cluster+(cluster/2); }
  lba=d->fat_lba+off/512; o=(u16)(off%512);
  if(fat_sector(drv,lba,0)) return 0xffff;
  if(d->fat16){
    if(o==511){ u8 lo=fat_buf[511];
      if(fat_sector(drv,lba+1,0)) return 0xffff;
      return lo|(fat_buf[0]<<8); }
    return rd16(fat_buf+o);
  } else {
    u16 v;
    if(o==511){ u8 lo=fat_buf[511];
      if(fat_sector(drv,lba+1,0)) return 0xffff;
      v=lo|(fat_buf[0]<<8); }
    else v=rd16(fat_buf+o);
    if(cluster&1) v>>=4; else v&=0x0fff;
    return v;
  }
}
static int fat_set(int drv,u16 cluster,u16 val){
  struct Drive*d=&drives[drv]; u32 off; u32 lba; u16 o; int f;
  if(d->fat16){ off=(u32)cluster*2; } else { off=(u32)cluster+(cluster/2); }
  lba=d->fat_lba+off/512; o=(u16)(off%512);
  for(f=0;f<d->nfats;f++){
    u32 l=lba+(u32)f*d->spf;
    if(fat_sector(drv,l,0)) return -1;
    if(d->fat16){
      if(o==511){
        fat_buf[511]=(u8)val;
        if(fat_sector(drv,l,1)) return -1;
        if(fat_sector(drv,l+1,0)) return -1;
        fat_buf[0]=(u8)(val>>8);
        if(fat_sector(drv,l+1,1)) return -1;
      } else {
        fat_buf[o]=(u8)val; fat_buf[o+1]=(u8)(val>>8);
        if(fat_sector(drv,l,1)) return -1;
      }
    } else {
      if(o==511){
        if(cluster&1){ fat_buf[511]=(fat_buf[511]&0x0f)|((val&0x0f)<<4); }
        else { fat_buf[511]=(u8)val; }
        if(fat_sector(drv,l,1)) return -1;
        if(fat_sector(drv,l+1,0)) return -1;
        if(cluster&1){ fat_buf[0]=(u8)(val>>4); }
        else { fat_buf[0]=(fat_buf[0]&0xf0)|((val>>8)&0x0f); }
        if(fat_sector(drv,l+1,1)) return -1;
      } else {
        u16 v=rd16(fat_buf+o);
        if(cluster&1) v=(v&0x000f)|((val&0x0fff)<<4);
        else v=(v&0xf000)|(val&0x0fff);
        fat_buf[o]=(u8)v; fat_buf[o+1]=(u8)(v>>8);
        if(fat_sector(drv,l,1)) return -1;
      }
    }
  }
  return 0;
}
static int cluster_eof(struct Drive*d,u16 c){
  return d->fat16 ? (c>=0xfff8) : (c>=0xff8);
}
static u16 cluster_alloc(int drv){
  struct Drive*d=&drives[drv]; u32 c;
  for(c=2;c<d->clusters+2;c++){
    if(fat_get(drv,(u16)c)==0){
      fat_set(drv,(u16)c,d->fat16?0xffff:0xfff);
      return (u16)c;
    }
  }
  return 0;
}
static void cluster_free_chain(int drv,u16 c){
  struct Drive*d=&drives[drv]; int guard=0;
  while(c>=2 && !cluster_eof(d,c) && guard++<70000){
    u16 n=fat_get(drv,c);
    fat_set(drv,c,0);
    c=n;
  }
}
static u32 cluster_lba(struct Drive*d,u16 c){
  return d->data_lba+(u32)(c-2)*d->spc;
}
static u32 free_clusters(int drv){
  struct Drive*d=&drives[drv]; u32 c,n=0;
  for(c=2;c<d->clusters+2;c++) if(fat_get(drv,(u16)c)==0) n++;
  return n;
}

/* directory entries */
struct DirEnt { u8 raw[32]; u16 dir_cluster; u16 index; int drv; };
static int dir_sector_read(int drv,u32 lba){
  if(dir_buf_drive==drv && dir_buf_lba==lba) return 0;
  if(disk_read(drv,lba,KERNEL_SEG,(u16)(u32)dir_buf)) return -1;
  dir_buf_drive=drv; dir_buf_lba=lba;
  return 0;
}
/* iterate directory: dir_cluster 0=root. idx is entry index.
   Returns 1 if entry filled (may be deleted/end marker), 0 past end, -1 err */
static int dir_get(int drv,u16 dir_cluster,u16 idx,u8*out){
  struct Drive*d=&drives[drv];
  if(dir_cluster==0){
    u32 lba; u16 o;
    if(idx>=d->root_entries) return 0;
    lba=d->root_lba+idx/16; o=(idx%16)*32;
    if(dir_sector_read(drv,lba)) return -1;
    memcpy(out,dir_buf+o,32);
    return 1;
  } else {
    u16 per_cluster=(u16)d->spc*16;
    u16 c=dir_cluster; u16 skip=idx/per_cluster; u16 within=idx%per_cluster;
    if(c<2||(u32)c>d->clusters+1) return 0;
    while(skip--){
      c=fat_get(drv,c);
      if(cluster_eof(d,c)||c<2||(u32)c>d->clusters+1) return 0;
    }
    { u32 lba=cluster_lba(d,c)+within/16; u16 o=(within%16)*32;
      if(dir_sector_read(drv,lba)) return -1;
      memcpy(out,dir_buf+o,32);
      return 1; }
  }
}
static int dir_put(int drv,u16 dir_cluster,u16 idx,u8*ent){
  struct Drive*d=&drives[drv];
  if(dir_cluster==0){
    u32 lba; u16 o;
    if(idx>=d->root_entries) return -1;
    lba=d->root_lba+idx/16; o=(idx%16)*32;
    if(dir_sector_read(drv,lba)) return -1;
    memcpy(dir_buf+o,ent,32);
    return disk_write(drv,lba,KERNEL_SEG,(u16)(u32)dir_buf);
  } else {
    u16 per_cluster=(u16)d->spc*16;
    u16 c=dir_cluster; u16 skip=idx/per_cluster; u16 within=idx%per_cluster;
    if(c<2||(u32)c>d->clusters+1) return -1;
    while(skip--){
      c=fat_get(drv,c);
      if(cluster_eof(d,c)||c<2||(u32)c>d->clusters+1) return -1;
    }
    { u32 lba=cluster_lba(d,c)+within/16; u16 o=(within%16)*32;
      if(dir_sector_read(drv,lba)) return -1;
      memcpy(dir_buf+o,ent,32);
      return disk_write(drv,lba,KERNEL_SEG,(u16)(u32)dir_buf); }
  }
}
static int dir_extend(int drv,u16 dir_cluster){
  /* append a zeroed cluster to a subdirectory; return 0 ok */
  struct Drive*d=&drives[drv]; u16 c=dir_cluster,last=dir_cluster,nc; int i;
  u32 guard=0;
  while(!cluster_eof(d,c)&&c>=2&&(u32)c<=d->clusters+1){
    if(++guard>d->clusters+2) return -1; /* FAT loop */
    last=c; c=fat_get(drv,c); }
  nc=cluster_alloc(drv);
  if(!nc) return -1;
  fat_set(drv,last,nc);
  memset(sector_buf,0,512);
  for(i=0;i<d->spc;i++)
    disk_write(drv,cluster_lba(d,nc)+i,KERNEL_SEG,(u16)(u32)sector_buf);
  dir_buf_lba=0xffffffffUL;
  return 0;
}
/* find free slot in directory, extending subdir if needed. -1 = full */
static int dir_free_slot(int drv,u16 dir_cluster){
  u8 ent[32]; u16 idx=0; int r;
  for(;;){
    r=dir_get(drv,dir_cluster,idx,ent);
    if(r==0){
      if(dir_cluster==0) return -1;
      if(dir_extend(drv,dir_cluster)) return -1;
      continue;
    }
    if(r<0) return -1;
    if(ent[0]==0x00||ent[0]==0xe5) return idx;
    idx++;
    if(idx>8192) return -1;
  }
}
static int name_match(const char*pat11,const u8*ent){
  int i;
  if(ent[0]==0x00||ent[0]==0xe5) return 0;
  for(i=0;i<11;i++){
    if(pat11[i]=='?') continue;
    if(pat11[i]!=(char)ent[i]) return 0;
  }
  return 1;
}
/* convert "NAME.EXT" or wildcard to 11-char padded pattern. 0 ok */
static int make_83(const char*name,char*out11,int wildcard){
  int i=0,o=0;
  for(i=0;i<11;i++) out11[i]=' ';
  i=0;
  while(name[i]&&name[i]!='.'&&o<8){
    char c=upc(name[i]);
    if(c=='*'&&wildcard){ while(o<8)out11[o++]='?'; i++; break; }
    if(c==' '||c=='/'||c=='\\'||c==':'||c=='<'||c=='>'||c=='|'||c=='"'||c=='+'||c=='='||c==','||c==';'||c=='['||c==']') return -1;
    out11[o++]=c; i++;
  }
  while(name[i]&&name[i]!='.') i++;
  if(name[i]=='.'){
    i++; o=8;
    while(name[i]&&o<11){
      char c=upc(name[i]);
      if(c=='*'&&wildcard){ while(o<11)out11[o++]='?'; break; }
      out11[o++]=c; i++;
    }
  }
  if(out11[0]==' ') return -1;
  return 0;
}
static void format_83(const u8*ent,char*out){
  int i,o=0;
  for(i=0;i<8;i++) if(ent[i]!=' ') out[o++]=ent[i];
  if(ent[8]!=' '){ out[o++]='.';
    for(i=8;i<11;i++) if(ent[i]!=' ') out[o++]=ent[i]; }
  out[o]=0;
}
/* Resolve path. Fills drv, parent dir cluster, final component (may be ""
   for root/dir itself), and full normalised path. Returns 0 ok, -1 error.
   If final component names an existing directory and want_dir, parent
   becomes that dir and final="". */
struct PathRes { int drv; u16 parent; char name[16]; char full[80]; };
static int resolve_path(const char*path,struct PathRes*pr,int want_dir){
  const char*p=path; int drv=cur_drive; char comp[16];
  u16 dir; char full[80];
  if(p[0]&&p[1]==':'){
    char c=upc(p[0]);
    if(c=='A') drv=0; else if(c=='C') drv=1; else if(c=='B') drv=0;
    else return -1;
    p+=2;
  }
  if(!drives[drv].present){
    if(drive_mount(drv)) return -1;
  }
  if(drv==0) drive_check_media(0);
  if(*p=='\\'||*p=='/'){ dir=0; scopy(full,"\\"); p++; }
  else { dir=drives[drv].curdir_cluster; scopy(full,drives[drv].curdir); }
  pr->name[0]=0;
  while(*p){
    int i=0;
    while(*p&&*p!='\\'&&*p!='/'){
      if(i<15) comp[i++]=*p;
      p++;
    }
    comp[i]=0;
    while(*p=='\\'||*p=='/') p++;
    if(comp[0]==0) continue;
    if(scmp(comp,".")==0) continue;
    if(scmp(comp,"..")==0){
      if(dir!=0){
        u8 ent[32];
        if(dir_get(drv,dir,1,ent)==1 && ent[0]=='.'&&ent[1]=='.')
          dir=rd16(ent+26);
        else dir=0;
        /* trim full */
        { int l=slen(full);
          if(l>1){ full[l-1]=0; while(l>1&&full[l-2]!='\\')l--; full[l-1]=0; }
          if(full[0]==0) scopy(full,"\\");
        }
      }
      continue;
    }
    if(*p==0 && !want_dir){
      scopy(pr->name,comp);
      pr->parent=dir; pr->drv=drv;
      if(full[slen(full)-1]!='\\') scat(full,"\\");
      scat(full,comp);
      scopy(pr->full,full);
      return 0;
    }
    /* component must be a directory */
    { char pat[11]; u8 ent[32]; u16 idx=0; int found=0;
      if(make_83(comp,pat,0)) return -1;
      for(;;){
        int r=dir_get(drv,dir,idx,ent);
        if(r<=0) break;
        if(ent[0]==0) break;
        if(name_match(pat,ent)&&(ent[11]&0x10)){ found=1; break; }
        idx++;
        if(idx>8192) break; /* bounded scan, FAT-loop safe */
      }
      if(!found) return -1;
      dir=rd16(ent+26);
      if(full[slen(full)-1]!='\\') scat(full,"\\");
      scat(full,comp); scat(full,"\\");
      /* normalise case in full: keep as typed upper */
      { int i; for(i=0;full[i];i++) full[i]=upc(full[i]); }
    }
  }
  pr->parent=dir; pr->drv=drv; pr->name[0]=0;
  scopy(pr->full,full);
  return 0;
}
/* find entry by name in parent dir; returns index or -1, fills ent */
static int dir_find(int drv,u16 parent,const char*name,u8*ent){
  char pat[11]; u16 idx=0;
  if(make_83(name,pat,0)) return -1;
  for(;;){
    int r=dir_get(drv,parent,idx,ent);
    if(r<=0) return -1;
    if(ent[0]==0) return -1;
    if(name_match(pat,ent)) return idx;
    idx++;
    if(idx>8192) return -1;
  }
}

/* ---------- open files ---------- */
#define MAX_HANDLES 20
struct Handle {
  int used; int drv; u16 parent; u16 index; /* dir entry location */
  u16 first_cluster; u32 size; u32 pos; int mode; /* 0 r 1 w 2 rw */
  u8 attr; int is_console; /* 1=stdin 2=stdout 3=stderr 4=aux 5=prn */
};
static struct Handle handles[MAX_HANDLES];
static u16 cur_psp=0;
static u16 dta_seg=0,dta_off=0x80;
static int last_error=0;
static u8 verify_flag=0;

static int handle_alloc(void){
  int i;
  for(i=5;i<MAX_HANDLES;i++) if(!handles[i].used){ handles[i].used=1; return i; }
  return -1;
}
static void ent_stamp(u8*ent){
  u16 d=dos_date(),t=dos_time();
  ent[22]=(u8)t; ent[23]=(u8)(t>>8); ent[24]=(u8)d; ent[25]=(u8)(d>>8);
}
static int file_open_path(const char*path,int mode,int create,int trunc){
  struct PathRes pr; u8 ent[32]; int idx,h;
  if(resolve_path(path,&pr,0)) return -2;
  if(pr.name[0]==0) return -2;
  idx=dir_find(pr.drv,pr.parent,pr.name,ent);
  if(idx<0){
    if(!create) return -2;
    idx=dir_free_slot(pr.drv,pr.parent);
    if(idx<0) return -5;
    memset(ent,0,32);
    { char pat[11]; if(make_83(pr.name,pat,0)) return -3; memcpy(ent,pat,11); }
    ent[11]=0x20; ent_stamp(ent);
    if(dir_put(pr.drv,pr.parent,(u16)idx,ent)) return -5;
  } else {
    if(ent[11]&0x10) return -5; /* directory */
    if((ent[11]&0x01)&&mode!=0) return -5; /* readonly */
    if(trunc){
      cluster_free_chain(pr.drv,rd16(ent+26));
      ent[26]=ent[27]=0; ent[28]=ent[29]=ent[30]=ent[31]=0;
      ent_stamp(ent);
      dir_put(pr.drv,pr.parent,(u16)idx,ent);
    }
  }
  h=handle_alloc();
  if(h<0) return -4;
  handles[h].drv=pr.drv; handles[h].parent=pr.parent; handles[h].index=(u16)idx;
  handles[h].first_cluster=rd16(ent+26);
  handles[h].size=rd32(ent+28); handles[h].pos=0; handles[h].mode=mode;
  handles[h].attr=ent[11]; handles[h].is_console=0;
  return h;
}
static int file_sync_entry(int h){
  struct Handle*hd=&handles[h]; u8 ent[32];
  if(dir_get(hd->drv,hd->parent,hd->index,ent)!=1) return -1;
  ent[26]=(u8)hd->first_cluster; ent[27]=(u8)(hd->first_cluster>>8);
  ent[28]=(u8)hd->size; ent[29]=(u8)(hd->size>>8);
  ent[30]=(u8)(hd->size>>16); ent[31]=(u8)(hd->size>>24);
  ent_stamp(ent);
  return dir_put(hd->drv,hd->parent,hd->index,ent);
}
/* locate cluster for file position; alloc if needed and extend=1.
   returns cluster or 0. Also gives offset within cluster. */
static u16 file_cluster_at(int h,u32 pos,int extend){
  struct Handle*hd=&handles[h];
  struct Drive*d=&drives[hd->drv];
  u32 csize=(u32)d->spc*512;
  u32 want=pos/csize; u32 i;
  u16 c=hd->first_cluster;
  if(c==0){
    if(!extend) return 0;
    c=cluster_alloc(hd->drv);
    if(!c) return 0;
    hd->first_cluster=c;
    /* zero it */
    memset(sector_buf,0,512);
    for(i=0;i<d->spc;i++)
      disk_write(hd->drv,cluster_lba(d,c)+i,KERNEL_SEG,(u16)(u32)sector_buf);
  }
  if(c<2||(u32)c>d->clusters+1) return 0;
  for(i=0;i<want;i++){
    u16 n=fat_get(hd->drv,c);
    if(cluster_eof(d,n)||n<2||(u32)n>d->clusters+1){
      if(!extend) return 0;
      n=cluster_alloc(hd->drv);
      if(!n) return 0;
      fat_set(hd->drv,c,n);
      memset(sector_buf,0,512);
      { u32 j; for(j=0;j<d->spc;j++)
        disk_write(hd->drv,cluster_lba(d,n)+j,KERNEL_SEG,(u16)(u32)sector_buf); }
    }
    c=n;
  }
  return c;
}
int handle_read(int h,char*buf,int n){
  return handle_read_far(h,KERNEL_SEG,(u16)(u32)buf,n);
}
int handle_read_far(int h,u16 seg,u16 off,int n){
  struct Handle*hd;
  int done=0;
  if(h<0||h>=MAX_HANDLES||!handles[h].used) return -1;
  hd=&handles[h];
  if(hd->is_console){
    if(hd->is_console==1){
      /* stdin: line buffered from keyboard or redirected file */
      if(stdin_handle>=0) return handle_read_far(stdin_handle,seg,off,n);
      { int c;
        while(done<n){
          c=bios_getkey();
          if((c&0xff)==3){ break_flag=1; }
          if((c&0xff)==13){ pokeb(seg,off+done,13); done++;
            if(done<n){pokeb(seg,off+done,10);done++;}
            con_raw_putc('\n'); break; }
          if((c&0xff)==8){ if(done>0){done--; con_raw_putc(8);con_raw_putc(' ');con_raw_putc(8);} continue; }
          if((c&0xff)==0) continue;
          pokeb(seg,off+done,(u8)c); done++;
          if(echo_on) con_raw_putc((char)c);
        }
        return done;
      }
    }
    return 0;
  }
  if(hd->mode==1) return -1;
  while(done<n && hd->pos<hd->size){
    struct Drive*d=&drives[hd->drv];
    u32 csize=(u32)d->spc*512;
    u16 c=file_cluster_at(h,hd->pos,0);
    u32 within; u32 lba; int chunk; u16 o;
    if(!c) break;
    within=hd->pos%csize;
    lba=cluster_lba(d,c)+within/512;
    o=(u16)(within%512);
    chunk=512-o;
    if(chunk>n-done) chunk=n-done;
    if((u32)chunk>hd->size-hd->pos) chunk=(int)(hd->size-hd->pos);
    if(disk_read(hd->drv,lba,KERNEL_SEG,(u16)(u32)sector_buf)) return done?done:-1;
    far_memcpy(seg,off+done,KERNEL_SEG,(u16)((u32)sector_buf+o),(u16)chunk);
    hd->pos+=chunk; done+=chunk;
  }
  return done;
}
int handle_write(int h,const char*buf,int n){
  return handle_write_far(h,KERNEL_SEG,(u16)(u32)buf,n);
}
int handle_write_far(int h,u16 seg,u16 off,int n){
  struct Handle*hd; int done=0;
  if(h<0||h>=MAX_HANDLES||!handles[h].used) return -1;
  hd=&handles[h];
  if(hd->is_console){
    int i;
    if(hd->is_console==2||hd->is_console==3){
      if(stdout_handle>=0 && h==1)
        return handle_write_far(stdout_handle,seg,off,n);
      for(i=0;i<n;i++) bios_tty((char)peekb(seg,off+i));
      return n;
    }
    if(hd->is_console==5){ /* printer via BIOS int17 */
      for(i=0;i<n;i++){
        struct Regs r; memset(&r,0,sizeof(r));
        r.ax=peekb(seg,off+i); r.dx=0; bios_int(0x17,&r);
      }
      return n;
    }
    return n;
  }
  if(hd->mode==0) return -1;
  if(n==0){ /* truncate at pos */
    struct Drive*d=&drives[hd->drv];
    if(hd->pos<hd->size){
      u16 c=file_cluster_at(h,hd->pos,0);
      if(c){
        u16 nxt=fat_get(hd->drv,c);
        fat_set(hd->drv,c,d->fat16?0xffff:0xfff);
        if(!cluster_eof(d,nxt)) cluster_free_chain(hd->drv,nxt);
      }
      if(hd->pos==0){
        cluster_free_chain(hd->drv,hd->first_cluster);
        hd->first_cluster=0;
      }
      hd->size=hd->pos;
      file_sync_entry(h);
    }
    return 0;
  }
  while(done<n){
    struct Drive*d=&drives[hd->drv];
    u32 csize=(u32)d->spc*512;
    u16 c=file_cluster_at(h,hd->pos,1);
    u32 within; u32 lba; int chunk; u16 o;
    if(!c) break;
    within=hd->pos%csize;
    lba=cluster_lba(d,c)+within/512;
    o=(u16)(within%512);
    chunk=512-o;
    if(chunk>n-done) chunk=n-done;
    if(o!=0||chunk<512){
      if(disk_read(hd->drv,lba,KERNEL_SEG,(u16)(u32)sector_buf)) return done?done:-1;
    }
    far_memcpy(KERNEL_SEG,(u16)((u32)sector_buf+o),seg,off+done,(u16)chunk);
    if(disk_write(hd->drv,lba,KERNEL_SEG,(u16)(u32)sector_buf)) return done?done:-1;
    hd->pos+=chunk; done+=chunk;
    if(hd->pos>hd->size) hd->size=hd->pos;
  }
  if(done) file_sync_entry(h);
  return done;
}
int handle_close(int h){
  if(h<0||h>=MAX_HANDLES||!handles[h].used) return -1;
  if(!handles[h].is_console && handles[h].mode!=0) file_sync_entry(h);
  handles[h].used=0;
  return 0;
}
static int delete_path(const char*path){
  struct PathRes pr; u8 ent[32]; int idx;
  if(resolve_path(path,&pr,0)) return -2;
  idx=dir_find(pr.drv,pr.parent,pr.name,ent);
  if(idx<0) return -2;
  if(ent[11]&0x18) return -5;
  cluster_free_chain(pr.drv,rd16(ent+26));
  ent[0]=0xe5;
  dir_put(pr.drv,pr.parent,(u16)idx,ent);
  return 0;
}
static int mkdir_path(const char*path){
  struct PathRes pr; u8 ent[32]; int idx; u16 c; int i;
  struct Drive*d;
  if(resolve_path(path,&pr,0)) return -2;
  if(dir_find(pr.drv,pr.parent,pr.name,ent)>=0) return -5;
  idx=dir_free_slot(pr.drv,pr.parent);
  if(idx<0) return -5;
  c=cluster_alloc(pr.drv);
  if(!c) return -5;
  d=&drives[pr.drv];
  memset(sector_buf,0,512);
  for(i=0;i<d->spc;i++)
    disk_write(pr.drv,cluster_lba(d,c)+i,KERNEL_SEG,(u16)(u32)sector_buf);
  memset(ent,0,32);
  memcpy(ent,".          ",11); ent[11]=0x10; ent_stamp(ent);
  ent[26]=(u8)c; ent[27]=(u8)(c>>8);
  dir_put(pr.drv,c,0,ent);
  memcpy(ent,"..         ",11);
  ent[26]=(u8)pr.parent; ent[27]=(u8)(pr.parent>>8);
  dir_put(pr.drv,c,1,ent);
  memset(ent,0,32);
  { char pat[11]; make_83(pr.name,pat,0); memcpy(ent,pat,11); }
  ent[11]=0x10; ent_stamp(ent);
  ent[26]=(u8)c; ent[27]=(u8)(c>>8);
  dir_put(pr.drv,pr.parent,(u16)idx,ent);
  return 0;
}
static int rmdir_path(const char*path){
  struct PathRes pr; u8 ent[32]; int idx; u16 c; u16 i=2;
  if(resolve_path(path,&pr,0)) return -2;
  idx=dir_find(pr.drv,pr.parent,pr.name,ent);
  if(idx<0) return -2;
  if(!(ent[11]&0x10)) return -5;
  c=rd16(ent+26);
  for(;;){
    u8 e2[32]; int r=dir_get(pr.drv,c,i,e2);
    if(r<=0) break;
    if(e2[0]==0) break;
    if(e2[0]!=0xe5) return -5; /* not empty */
    i++;
  }
  cluster_free_chain(pr.drv,c);
  ent[0]=0xe5;
  dir_put(pr.drv,pr.parent,(u16)idx,ent);
  return 0;
}
static int rename_path(const char*oldp,const char*newp){
  struct PathRes pr,pr2; u8 ent[32]; int idx,idx2;
  if(resolve_path(oldp,&pr,0)) return -2;
  if(resolve_path(newp,&pr2,0)) return -2;
  if(pr.drv!=pr2.drv) return -17;
  idx=dir_find(pr.drv,pr.parent,pr.name,ent);
  if(idx<0) return -2;
  if(dir_find(pr2.drv,pr2.parent,pr2.name,ent)>=0) return -5;
  idx=dir_find(pr.drv,pr.parent,pr.name,ent);
  if(pr.parent==pr2.parent){
    char pat[11]; make_83(pr2.name,pat,0); memcpy(ent,pat,11);
    return dir_put(pr.drv,pr.parent,(u16)idx,ent);
  }
  idx2=dir_free_slot(pr2.drv,pr2.parent);
  if(idx2<0) return -5;
  { char pat[11]; make_83(pr2.name,pat,0); memcpy(ent,pat,11); }
  dir_put(pr2.drv,pr2.parent,(u16)idx2,ent);
  ent[0]=0xe5;
  dir_put(pr.drv,pr.parent,(u16)idx,ent);
  return 0;
}

/* ---------- memory allocator (MCB chain) ---------- */
static u16 mem_top_para=0xa000;
static void mem_init(void){
  struct Regs r; memset(&r,0,sizeof(r)); r.ax=0; bios_int(0x12,&r);
  if(r.ax>=128 && r.ax<=640) mem_top_para=(u16)(r.ax*64);
  /* one free block: MCB at MEM_START_PARA-1 */
  pokeb(MEM_START_PARA-1,0,'Z');
  pokew(MEM_START_PARA-1,1,0);
  pokew(MEM_START_PARA-1,3,mem_top_para-MEM_START_PARA);
}
static u16 mem_alloc(u16 paras,u16 owner){
  u16 seg=MEM_START_PARA-1;
  for(;;){
    u8 sig=peekb(seg,0); u16 own=peekw(seg,1); u16 size=peekw(seg,3);
    if(own==0 && size>=paras){
      if(size>paras+1){
        u16 nseg=seg+1+paras;
        pokeb(nseg,0,sig);
        pokew(nseg,1,0);
        pokew(nseg,3,size-paras-1);
        pokeb(seg,0,'M');
        pokew(seg,3,paras);
      }
      pokew(seg,1,owner?owner:cur_psp);
      return seg+1;
    }
    if(sig=='Z') return 0;
    seg=seg+1+size;
    if(seg>=mem_top_para) return 0;
  }
}
static u16 mem_largest(void){
  u16 seg=MEM_START_PARA-1; u16 best=0;
  for(;;){
    u8 sig=peekb(seg,0); u16 own=peekw(seg,1); u16 size=peekw(seg,3);
    if(own==0&&size>best)best=size;
    if(sig=='Z')break;
    seg=seg+1+size;
    if(seg>=mem_top_para)break;
  }
  return best;
}
static void mem_coalesce(void){
  { u16 s=MEM_START_PARA-1;
    for(;;){
      u8 sig=peekb(s,0); u16 size=peekw(s,3);
      if(sig=='Z')break;
      { u16 n=s+1+size;
        if(peekw(s,1)==0 && peekw(n,1)==0){
          pokeb(s,0,peekb(n,0));
          pokew(s,3,size+1+peekw(n,3));
          continue;
        }
      }
      s=s+1+size;
      if(s>=mem_top_para)break;
    }
  }
}
static int mem_free(u16 seg){
  u16 mcb=seg-1;
  if(peekb(mcb,0)!='M'&&peekb(mcb,0)!='Z') return -1;
  pokew(mcb,1,0);
  mem_coalesce();
  return 0;
}
static int mem_resize(u16 seg,u16 paras){
  u16 mcb=seg-1; u16 size=peekw(mcb,3);
  if(paras==size) return 0;
  if(paras<size){
    u16 nseg=mcb+1+paras;
    pokeb(nseg,0,peekb(mcb,0));
    pokew(nseg,1,0);
    pokew(nseg,3,size-paras-1);
    pokeb(mcb,0,'M');
    pokew(mcb,3,paras);
    mem_free(nseg+1); /* coalesce */
    return 0;
  }
  /* grow into next free block */
  if(peekb(mcb,0)=='M'){
    u16 n=mcb+1+size;
    if(peekw(n,1)==0 && size+1+peekw(n,3)>=paras){
      u16 total=size+1+peekw(n,3);
      if(total>paras+1){
        u16 nseg=mcb+1+paras;
        pokeb(nseg,0,peekb(n,0));
        pokew(nseg,1,0);
        pokew(nseg,3,total-paras-1);
        pokeb(mcb,0,'M');
      } else {
        pokeb(mcb,0,peekb(n,0));
        paras=total;
      }
      pokew(mcb,3,paras);
      return 0;
    }
  }
  return -1;
}
static void mem_free_owner(u16 owner){
  u16 seg=MEM_START_PARA-1;
  for(;;){
    u8 sig=peekb(seg,0); u16 size=peekw(seg,3);
    if(peekw(seg,1)==owner) pokew(seg,1,0);
    if(sig=='Z')break;
    seg=seg+1+size;
    if(seg>=mem_top_para)break;
  }
  mem_coalesce();
}

/* ---------- environment ---------- */
static char master_env[768];
static int env_len(void){
  int i=0;
  if(!master_env[0]) return 1;
  while(master_env[i]||master_env[i+1]) i++;
  return i+2;
}
char *env_get(const char*name){
  char*p=master_env; int nl=slen(name);
  while(*p){
    if(snicmp(p,name,nl)==0&&p[nl]=='=') return p+nl+1;
    p+=slen(p)+1;
  }
  return NULL;
}
int env_set(const char*name,const char*val){
  char*p=master_env; int nl=slen(name);
  while(*p){
    if(snicmp(p,name,nl)==0&&p[nl]=='='){
      int oldlen=slen(p)+1;
      int rest=env_len()-(int)(p-master_env)-oldlen;
      memcpy(p,p+oldlen,rest);
      break;
    }
    p+=slen(p)+1;
  }
  if(val&&*val){
    int cur=env_len()-1; /* position of final NUL pair start */
    int need=nl+1+slen(val)+1;
    if(cur+need+1>=(int)sizeof(master_env)) return -1;
    memcpy(master_env+cur,name,nl);
    master_env[cur+nl]='=';
    scopy(master_env+cur+nl+1,val);
    master_env[cur+need]=0;
  }
  return 0;
}

/* ---------- EXEC ---------- */
static u16 shell_psp=0;
static int exit_code=0;
static int exec_depth=0;
struct ExecState {
  u16 psp; u16 dta_seg,dta_off; int cur_drive;
  struct Handle handles[MAX_HANDLES];
  int stdout_h,stdin_h;
};
static struct ExecState exec_stack[3];

static void build_psp(u16 psp,u16 env_seg,u16 mem_top,const char*tail,
                      const char*progpath){
  int i;
  far_memset(psp,0,0,256);
  pokeb(psp,0,0xcd); pokeb(psp,1,0x20);       /* INT 20h */
  pokew(psp,2,mem_top);
  pokeb(psp,5,0x9a);                          /* CALL FAR CP/M entry */
  pokew(psp,6,0); pokew(psp,8,0x1000);
  /* vectors 22,23,24 saved */
  for(i=0;i<3;i++){
    pokew(psp,0x0a+i*4,peekw(0,(0x22+i)*4));
    pokew(psp,0x0c+i*4,peekw(0,(0x22+i)*4+2));
  }
  pokew(psp,0x16,cur_psp);                    /* parent PSP */
  pokew(psp,0x2c,env_seg);
  /* command tail */
  { int l=slen(tail); if(l>126)l=126;
    pokeb(psp,0x80,(u8)l);
    for(i=0;i<l;i++) pokeb(psp,0x81+i,tail[i]);
    pokeb(psp,0x81+l,13);
  }
  (void)progpath;
}
static void parse_fcb(const char*tail,u16 psp,u16 off){
  /* very small FCB parser: first token */
  char name[16]; int i=0;
  while(*tail==' ')tail++;
  while(tail[i]&&tail[i]!=' '&&i<15){name[i]=tail[i];i++;}
  name[i]=0;
  far_memset(psp,off,0,16);
  if(name[1]==':'){ pokeb(psp,off,upc(name[0])-'A'+1); }
  { char pat[11];
    const char*nm=(name[1]==':')?name+2:name;
    if(make_83(nm,pat,1)==0){
      int j; for(j=0;j<11;j++) pokeb(psp,off+1+j,pat[j]);
    } else {
      int j; for(j=0;j<11;j++) pokeb(psp,off+1+j,' ');
    }
  }
}
/* Load and run a .COM/.EXE. Returns exit code or negative error. */
int exec_program(const char*path,const char*tail){
  struct PathRes pr; u8 ent[32]; int idx,h;
  u32 fsize; u16 first_cluster;
  u16 env_seg,psp,alloc_paras,load_seg,ip,cs,ss,sp;
  int is_exe=0;
  u8 hdr[32];
  if(exec_depth>=3) return -8;
  if(resolve_path(path,&pr,0)) return -2;
  idx=dir_find(pr.drv,pr.parent,pr.name,ent);
  if(idx<0) return -2;
  fsize=rd32(ent+28); first_cluster=rd16(ent+26);
  h=file_open_path(path,0,0,0);
  if(h<0) return h;
  if(handle_read(h,(char*)hdr,32)<2){ handle_close(h); return -11; }
  is_exe=(hdr[0]=='M'&&hdr[1]=='Z');
  /* environment block */
  { int el=env_len();
    env_seg=mem_alloc((u16)((el+2+80+15)/16),0xffff);
    if(!env_seg){ handle_close(h); return -8; }
    far_memcpy(env_seg,0,KERNEL_SEG,(u16)(u32)master_env,(u16)el);
    /* append program path after double NUL + count word */
    pokew(env_seg,el,1);
    { int i; for(i=0;path[i];i++) pokeb(env_seg,el+2+i,upc(path[i]));
      pokeb(env_seg,el+2+i,0); }
  }
  if(is_exe){
    u16 hdr_paras=rd16(hdr+8);
    u32 image_size=(u32)rd16(hdr+4)*512;
    u16 min_alloc=rd16(hdr+10),max_alloc=rd16(hdr+12);
    u32 need;
    if(rd16(hdr+2)) image_size=image_size-512+rd16(hdr+2);
    if(image_size>fsize) image_size=fsize;
    need=(image_size-(u32)hdr_paras*16+15)/16+0x10+min_alloc;
    if(max_alloc==0xffff){
      alloc_paras=mem_largest();
      if(alloc_paras<need){ handle_close(h); mem_free(env_seg); return -8; }
    } else {
      alloc_paras=(u16)need;
      if(alloc_paras<0x20)alloc_paras=0x20;
    }
    psp=mem_alloc(alloc_paras,0xffff);
    if(!psp){ handle_close(h); mem_free(env_seg); return -8; }
    load_seg=psp+0x10;
    /* read image */
    { u32 to_read=image_size-(u32)hdr_paras*16; u32 done=0;
      handles[h].pos=(u32)hdr_paras*16;
      while(done<to_read){
        int chunk=(to_read-done>8192)?8192:(int)(to_read-done);
        int got=handle_read_far(h,load_seg+(u16)(done/16),(u16)(done%16),chunk);
        if(got<=0) break;
        done+=got;
      }
    }
    /* relocations */
    { int nrel=rd16(hdr+6); u16 rel_off=rd16(hdr+24); int i;
      for(i=0;i<nrel;i++){
        u8 rb[4];
        handles[h].pos=rel_off+(u32)i*4;
        if(handle_read(h,(char*)rb,4)<4) break;
        { u16 ro=rd16(rb),rs=rd16(rb+2);
          u16 seg=load_seg+rs;
          pokew(seg,ro,peekw(seg,ro)+load_seg);
        }
      }
    }
    cs=load_seg+rd16(hdr+22);
    ip=rd16(hdr+20);
    ss=load_seg+rd16(hdr+14);
    sp=rd16(hdr+16);
  } else {
    u32 need=0x10+(fsize+15)/16+0x40;
    alloc_paras=mem_largest();
    if(alloc_paras<need){ handle_close(h); mem_free(env_seg); return -8; }
    /* COM programs often expect lots of memory; give largest block */
    psp=mem_alloc(alloc_paras,0xffff);
    if(!psp){ handle_close(h); mem_free(env_seg); return -8; }
    load_seg=psp;
    handles[h].pos=0;
    { u32 done=0;
      while(done<fsize){
        int chunk=(fsize-done>8192)?8192:(int)(fsize-done);
        int got=handle_read_far(h,psp+0x10+(u16)(done/16),(u16)(done%16),chunk);
        if(got<=0) break;
        done+=got;
      }
    }
    cs=psp; ip=0x100; ss=psp;
    sp=(u16)((alloc_paras<0x1000?alloc_paras*16:0xfffe)-2);
    pokew(psp,sp,0); /* return address 0 -> INT 20h at PSP:0 */
  }
  handle_close(h);
  /* owner fixups */
  pokew(psp-1,1,psp);
  pokew(env_seg-1,1,psp);
  build_psp(psp,env_seg,psp+alloc_paras,tail,path);
  parse_fcb(tail,psp,0x5c);
  { const char*t=tail; while(*t==' ')t++; while(*t&&*t!=' ')t++;
    parse_fcb(t,psp,0x6c); }
  /* save state */
  { struct ExecState*st=&exec_stack[exec_depth];
    st->psp=cur_psp; st->dta_seg=dta_seg; st->dta_off=dta_off;
    st->cur_drive=cur_drive;
    memcpy(st->handles,handles,sizeof(handles));
    st->stdout_h=stdout_handle; st->stdin_h=stdin_handle;
  }
  exec_depth++;
  cur_psp=psp; dta_seg=psp; dta_off=0x80;
  stdout_handle=-1; stdin_handle=-1;
  exit_code=0;
  exec_jump(psp,cs,ip,ss,sp,0);
  /* termination returns here via terminate_to_kernel */
  exec_depth--;
  { struct ExecState*st=&exec_stack[exec_depth];
    int i;
    /* close files opened by child */
    for(i=5;i<MAX_HANDLES;i++)
      if(handles[i].used&&!st->handles[i].used) handle_close(i);
    memcpy(handles,st->handles,sizeof(handles));
    cur_psp=st->psp; dta_seg=st->dta_seg; dta_off=st->dta_off;
    stdout_handle=st->stdout_h; stdin_handle=st->stdin_h;
    /* restore vectors 22-24 from child PSP */
    for(i=0;i<3;i++){
      pokew(0,(0x22+i)*4,peekw(psp,0x0a+i*4));
      pokew(0,(0x22+i)*4+2,peekw(psp,0x0c+i*4));
    }
  }
  mem_free_owner(psp);
  return exit_code;
}
static void program_terminate(int code,int keep_paras){
  exit_code=code;
  if(keep_paras>0){
    /* shrink program block, keep resident */
    mem_resize(cur_psp,(u16)keep_paras);
    pokew(cur_psp-1,1,cur_psp);
  }
  terminate_to_kernel();
}

/* ---------- INT 21h ---------- */
static void set_error(struct Regs*r,int code){
  r->flags|=1; r->ax=(u16)code; last_error=code;
}
static void clear_error(struct Regs*r){ r->flags&=~1; }
static void far_to_near_str(u16 seg,u16 off,char*buf,int max){
  int i=0;
  while(i<max-1){ char c=(char)peekb(seg,off+i); if(!c)break; buf[i++]=c; }
  buf[i]=0;
}
static int find_first_next(struct Regs*r,int first){
  /* DTA layout: 0 drv,1..11 pattern,12 attr,13..14 dir cluster,
     15..16 index,17..20 reserved,21 attr found,22..23 time,24..25 date,
     26..29 size,30..42 name */
  char pat[12]; u8 want_attr; u16 dir_cluster; u16 idx;
  int drv;
  if(first){
    char path[80]; struct PathRes pr;
    far_to_near_str(r->ds,r->dx,path,sizeof(path));
    want_attr=(u8)r->cx;
    if(resolve_path(path,&pr,0)){
      /* maybe path is a directory itself */
      if(resolve_path(path,&pr,1)==0 && pr.name[0]==0){
        /* searching a directory: list its contents with *.* */
        drv=pr.drv; dir_cluster=pr.parent;
        memcpy(pat,"???????????",11); pat[11]=0;
        idx=0;
        goto store_state;
      }
      set_error(r,2); return 0;
    }
    drv=pr.drv; dir_cluster=pr.parent;
    if(make_83(pr.name,pat,1)){ set_error(r,2); return 0; }
    pat[11]=0;
    idx=0;
store_state:
    pokeb(dta_seg,dta_off,(u8)drv);
    { int i; for(i=0;i<11;i++) pokeb(dta_seg,dta_off+1+i,pat[i]); }
    pokeb(dta_seg,dta_off+12,want_attr);
    pokew(dta_seg,dta_off+13,dir_cluster);
    pokew(dta_seg,dta_off+15,idx);
  } else {
    drv=peekb(dta_seg,dta_off);
    { int i; for(i=0;i<11;i++) pat[i]=(char)peekb(dta_seg,dta_off+1+i); pat[11]=0; }
    want_attr=peekb(dta_seg,dta_off+12);
    dir_cluster=peekw(dta_seg,dta_off+13);
    idx=peekw(dta_seg,dta_off+15);
  }
  { int scanned=0;
  for(;;){
    u8 ent[32]; int rr;
    if(++scanned>4096){ set_error(r,18); return 0; }
    rr=dir_get(drv,dir_cluster,idx,ent);
    if(rr<=0||ent[0]==0){ set_error(r,18); return 0; }
    idx++;
    if(ent[0]==0xe5) continue;
    if(ent[11]&0x08){ if(!(want_attr&0x08)) continue; }
    else {
      if((ent[11]&0x02)&&!(want_attr&0x02)) continue;
      if((ent[11]&0x04)&&!(want_attr&0x04)) continue;
      if((ent[11]&0x10)&&!(want_attr&0x10)) continue;
    }
    if(!name_match(pat,ent)) continue;
    pokew(dta_seg,dta_off+15,idx);
    pokeb(dta_seg,dta_off+21,ent[11]);
    pokew(dta_seg,dta_off+22,rd16(ent+22));
    pokew(dta_seg,dta_off+24,rd16(ent+24));
    pokew(dta_seg,dta_off+26,rd16(ent+28));
    pokew(dta_seg,dta_off+28,rd16(ent+30));
    { char nm[16]; int i;
      format_83(ent,nm);
      for(i=0;nm[i];i++) pokeb(dta_seg,dta_off+30+i,nm[i]);
      pokeb(dta_seg,dta_off+30+i,0);
    }
    clear_error(r); r->ax=0;
    return 0;
  }
  }
}
static void fcb_dispatch(struct Regs*r);
void int21_dispatch(struct Regs*r){
  u8 ah=(u8)(r->ax>>8);
  clear_error(r);
  switch(ah){
  case 0x00: program_terminate(0,0); break;
  case 0x01: case 0x07: case 0x08: { /* char input */
    if(stdin_handle>=0){ char c; int n=handle_read(stdin_handle,&c,1);
      r->ax=(n==1)?(u8)c:0x1a; }
    else { int k=bios_getkey(); r->ax=(u8)k;
      if(ah==0x01 && (r->ax&0xff)>=32) con_raw_putc((char)r->ax);
      if((r->ax&0xff)==0){ /* extended: next call returns scan; simplify */
        r->ax=(u8)(k>>8); }
    }
    break; }
  case 0x02: bios_tty((char)r->dx); r->ax=(r->ax&0xff00)|(r->dx&0xff); break;
  case 0x05: { struct Regs pr; memset(&pr,0,sizeof(pr));
    pr.ax=r->dx&0xff; pr.dx=0; bios_int(0x17,&pr); break; }
  case 0x06: /* direct console io */
    if((r->dx&0xff)==0xff){
      if(bios_key_ready()){ int k=bios_getkey(); r->ax=(u8)k; r->flags&=~0x40; }
      else { r->ax=0; r->flags|=0x40; }
    } else bios_tty((char)r->dx);
    break;
  case 0x09: { u16 o=r->dx; char c;
    while((c=(char)peekb(r->ds,o))!='$'&&c){ bios_tty(c); o++; }
    r->ax=(r->ax&0xff00)|'$'; break; }
  case 0x0a: { /* buffered input */
    u16 o=r->dx; int max=peekb(r->ds,o); int n=0;
    for(;;){
      int k=bios_getkey(); char c=(char)k;
      if(c==13){ con_raw_putc('\n'); break; }
      if(c==8){ if(n>0){n--;con_raw_putc(8);con_raw_putc(' ');con_raw_putc(8);} continue; }
      if(c==3){ break_flag=1; break; }
      if(c==0) continue;
      if(n<max-1){ pokeb(r->ds,o+2+n,c); n++; con_raw_putc(c); }
    }
    pokeb(r->ds,o+1,(u8)n);
    pokeb(r->ds,o+2+n,13);
    break; }
  case 0x0b: r->ax=(bios_key_ready()?0xff:0x00); break;
  case 0x0c: { /* flush + input */
    while(bios_key_ready()) bios_getkey();
    if((r->ax&0xff)==0x01||(r->ax&0xff)==0x06||(r->ax&0xff)==0x07||
       (r->ax&0xff)==0x08||(r->ax&0xff)==0x0a){
      struct Regs r2=*r; r2.ax=((r->ax&0xff)<<8);
      int21_dispatch(&r2); *r=r2;
    }
    break; }
  case 0x0d: break; /* disk reset */
  case 0x0e: { int d=r->dx&0xff;
    if(d==0||d==1){ if(drive_mount(0)==0) cur_drive=0; }
    else if(d==2){ if(drive_mount(1)==0) cur_drive=1; }
    r->ax=3; break; }
  case 0x19: r->ax=cur_drive==0?0:2; break;
  case 0x1a: dta_seg=r->ds; dta_off=r->dx; break;
  case 0x2f: r->es=dta_seg; r->bx=dta_off; break;
  case 0x25: pokew(0,(r->ax&0xff)*4,r->dx); pokew(0,(r->ax&0xff)*4+2,r->ds); break;
  case 0x35: r->bx=peekw(0,(r->ax&0xff)*4); r->es=peekw(0,(r->ax&0xff)*4+2); break;
  case 0x30: r->ax=0x0005; r->bx=0x4952; r->cx=0; break; /* DOS 5.0, OEM 'RI' */
  case 0x2a: { int y,mo,d,h,mi,s; get_datetime(&y,&mo,&d,&h,&mi,&s);
    r->cx=y; r->dx=(mo<<8)|d; r->ax=day_of_week(y,mo,d); break; }
  case 0x2b: { int y=r->cx,mo=r->dx>>8,d=r->dx&0xff;
    if(mo>=1&&mo<=12&&d>=1&&d<=31){ set_date(y,mo,d); r->ax=0; }
    else r->ax=0xff; break; }
  case 0x2c: { int y,mo,d,h,mi,s; get_datetime(&y,&mo,&d,&h,&mi,&s);
    r->cx=(h<<8)|mi; r->dx=(s<<8); break; }
  case 0x2d: { int h=r->cx>>8,mi=r->cx&0xff,s=r->dx>>8;
    if(h<24&&mi<60&&s<60){ set_time(h,mi,s); r->ax=0; } else r->ax=0xff;
    break; }
  case 0x36: { int d=(r->ax&0xff); int drv;
    if(d==0) drv=cur_drive; else if(d==1||d==2) drv=0; else if(d==3) drv=1;
    else { r->ax=0xffff; break; }
    if(!drives[drv].present&&drive_mount(drv)){ r->ax=0xffff; break; }
    r->ax=drives[drv].spc;
    r->bx=(u16)free_clusters(drv);
    r->cx=512;
    r->dx=(u16)drives[drv].clusters;
    break; }
  case 0x1b: case 0x1c: case 0x1f: case 0x32: {
    int drv=cur_drive;
    if(ah==0x1c||ah==0x32){ int d=r->dx&0xff;
      drv=(d==0)?cur_drive:(d==3?1:0); }
    if(!drives[drv].present&&drive_mount(drv)){ r->ax=0xff; break; }
    r->ax=drives[drv].spc; r->cx=512; r->dx=(u16)drives[drv].clusters;
    r->ds=KERNEL_SEG; r->bx=(u16)(u32)&drives[drv].label;
    break; }
  case 0x39: case 0x3a: case 0x3b: case 0x41: {
    char path[80]; int rc;
    far_to_near_str(r->ds,r->dx,path,sizeof(path));
    if(ah==0x39) rc=mkdir_path(path);
    else if(ah==0x3a) rc=rmdir_path(path);
    else if(ah==0x41) rc=delete_path(path);
    else {
      struct PathRes pr;
      if(resolve_path(path,&pr,1)==0){
        cur_drive=pr.drv;
        drives[pr.drv].curdir_cluster=pr.parent;
        scopy(drives[pr.drv].curdir,pr.full);
        if(drives[pr.drv].curdir[0]==0) scopy(drives[pr.drv].curdir,"\\");
        rc=0;
      } else rc=-3;
    }
    if(rc) set_error(r,-rc); else r->ax=0;
    break; }
  case 0x47: { int d=r->dx&0xff; int drv=(d==0)?cur_drive:(d==3?1:0);
    const char*p=drives[drv].curdir; int i=0;
    if(p[0]=='\\')p++;
    while(p[i]){ pokeb(r->ds,r->si+i,p[i]); i++; }
    pokeb(r->ds,r->si+i,0);
    r->ax=0x0100; break; }
  case 0x3c: case 0x3d: case 0x5a: case 0x5b: {
    char path[80]; int mode,h;
    far_to_near_str(r->ds,r->dx,path,sizeof(path));
    if(ah==0x3d){ mode=r->ax&3; h=file_open_path(path,mode,0,0); }
    else if(ah==0x3c){ h=file_open_path(path,2,1,1);
      if(h>=0){ handles[h].attr=(u8)r->cx; } }
    else if(ah==0x5b){ h=file_open_path(path,2,1,0);
      if(h>=0&&handles[h].size>0){ handle_close(h); set_error(r,80); break; } }
    else { set_error(r,1); break; }
    if(h<0) set_error(r,-h); else r->ax=h;
    break; }
  case 0x3e: if(handle_close(r->bx)) set_error(r,6); else r->ax=0; break;
  case 0x3f: { int n=handle_read_far(r->bx,r->ds,r->dx,r->cx);
    if(n<0) set_error(r,6); else r->ax=n; break; }
  case 0x40: { int n=handle_write_far(r->bx,r->ds,r->dx,r->cx);
    if(n<0) set_error(r,6); else r->ax=n; break; }
  case 0x42: { int h=r->bx; u32 off=((u32)r->cx<<16)|r->dx; s32 so=(s32)off;
    if(h<0||h>=MAX_HANDLES||!handles[h].used){ set_error(r,6); break; }
    switch(r->ax&0xff){
      case 0: handles[h].pos=(u32)so; break;
      case 1: handles[h].pos=(u32)((s32)handles[h].pos+so); break;
      case 2: handles[h].pos=(u32)((s32)handles[h].size+so); break;
      default: set_error(r,1); goto seek_done;
    }
    r->ax=(u16)handles[h].pos; r->dx=(u16)(handles[h].pos>>16);
    seek_done: break; }
  case 0x43: { char path[80]; struct PathRes pr; u8 ent[32]; int idx;
    far_to_near_str(r->ds,r->dx,path,sizeof(path));
    if(resolve_path(path,&pr,0)){ set_error(r,2); break; }
    idx=dir_find(pr.drv,pr.parent,pr.name,ent);
    if(idx<0){ set_error(r,2); break; }
    if((r->ax&0xff)==0){ r->cx=ent[11]; }
    else { ent[11]=(u8)r->cx; dir_put(pr.drv,pr.parent,(u16)idx,ent); }
    r->ax=0; break; }
  case 0x44: /* IOCTL */
    if((r->ax&0xff)==0){ int h=r->bx;
      if(h<0||h>=MAX_HANDLES||!handles[h].used){ set_error(r,6); break; }
      r->dx=handles[h].is_console?0x80d3:0x0040;
      r->ax=r->dx;
    } else if((r->ax&0xff)==1){ r->ax=0; }
    else set_error(r,1);
    break;
  case 0x45: { int h=r->bx; int nh;
    if(h<0||h>=MAX_HANDLES||!handles[h].used){ set_error(r,6); break; }
    nh=handle_alloc(); if(nh<0){ set_error(r,4); break; }
    handles[nh]=handles[h]; r->ax=nh; break; }
  case 0x46: { int h=r->bx,nh=r->cx;
    if(h<0||h>=MAX_HANDLES||!handles[h].used||nh>=MAX_HANDLES){ set_error(r,6); break; }
    if(handles[nh].used) handle_close(nh);
    handles[nh]=handles[h]; handles[nh].used=1; r->ax=nh; break; }
  case 0x4e: find_first_next(r,1); break;
  case 0x4f: find_first_next(r,0); break;
  case 0x56: { char oldp[80],newp[80]; int rc;
    far_to_near_str(r->ds,r->dx,oldp,sizeof(oldp));
    far_to_near_str(r->es,r->di,newp,sizeof(newp));
    rc=rename_path(oldp,newp);
    if(rc) set_error(r,-rc); else r->ax=0;
    break; }
  case 0x57: { int h=r->bx;
    if(h<0||h>=MAX_HANDLES||!handles[h].used){ set_error(r,6); break; }
    if((r->ax&0xff)==0){
      u8 ent[32];
      if(dir_get(handles[h].drv,handles[h].parent,handles[h].index,ent)==1){
        r->cx=rd16(ent+22); r->dx=rd16(ent+24);
      } else { r->cx=dos_time(); r->dx=dos_date(); }
    }
    r->ax=0; break; }
  case 0x48: { u16 seg=mem_alloc(r->bx,cur_psp);
    if(!seg){ r->bx=mem_largest(); set_error(r,8); }
    else r->ax=seg;
    break; }
  case 0x49: if(mem_free(r->es)) set_error(r,9); else r->ax=0; break;
  case 0x4a: if(mem_resize(r->es,r->bx)){ r->bx=mem_largest(); set_error(r,8); }
    else r->ax=0; break;
  case 0x4b: { /* EXEC */
    char path[80]; char tail[128];
    u16 pb_off=r->bx;
    u16 tail_off=peekw(r->es,pb_off+2), tail_seg=peekw(r->es,pb_off+4);
    int rc;
    if((r->ax&0xff)!=0){ set_error(r,1); break; }
    far_to_near_str(r->ds,r->dx,path,sizeof(path));
    { int l=peekb(tail_seg,tail_off); int i;
      if(l>126)l=126;
      for(i=0;i<l;i++) tail[i]=(char)peekb(tail_seg,tail_off+1+i);
      tail[l]=0;
      while(l>0&&(tail[l-1]==13||tail[l-1]==' ')) tail[--l]=0;
    }
    rc=exec_program(path,tail);
    if(rc<0) set_error(r,-rc); else r->ax=0;
    break; }
  case 0x4c: program_terminate(r->ax&0xff,0); break;
  case 0x31: pokew(cur_psp-1,1,8); /* keep resident, system-owned */
    program_terminate(r->ax&0xff,r->dx); break;
  case 0x4d: r->ax=exit_code; break;
  case 0x51: case 0x62: r->bx=cur_psp; break;
  case 0x50: cur_psp=r->bx; break;
  case 0x59: r->ax=last_error; r->bx=0; r->cx=0; break;
  case 0x54: r->ax=verify_flag; break;
  case 0x2e: verify_flag=(u8)(r->ax&0xff); break;
  case 0x33:
    if((r->ax&0xff)==0) r->dx=1;
    else if((r->ax&0xff)==5) r->dx=0;
    break;
  case 0x37: r->ax=0; r->dx='/'; break;
  case 0x38: set_error(r,1); break;
  case 0x5d: case 0x5e: case 0x5f: set_error(r,1); break;
  case 0x65: case 0x66: set_error(r,1); break;
  case 0xf1: /* private: remount drive AL (0=A,1=C) after format */
    if(drive_mount((r->ax&0xff)?1:0)) set_error(r,1); else clear_error(r);
    break;
  case 0xf0: shell_run(); r->ax=0; break; /* AMDesk private: COMMAND.COM */
  default:
    /* FCB functions 0x0f-0x28 minimal */
    if(ah>=0x0f&&ah<=0x28){ fcb_dispatch(r); break; }
    set_error(r,1);
    break;
  }
}
/* FCB support: map FCB to a handle stored in FCB reserved bytes */
static void fcb_dispatch(struct Regs*r){
  u8 ah=(u8)(r->ax>>8);
  u16 fcb=r->dx; u16 seg=r->ds;
  int drv=peekb(seg,fcb);
  char name[16]; int i,o=0;
  for(i=0;i<8;i++){ char c=(char)peekb(seg,fcb+1+i); if(c!=' ')name[o++]=c; }
  if(peekb(seg,fcb+9)!=' '){ name[o++]='.';
    for(i=0;i<3;i++){ char c=(char)peekb(seg,fcb+9+i); if(c!=' ')name[o++]=c; } }
  name[o]=0;
  if(ah==0x0f||ah==0x16){ /* open/create */
    char path[24]; int h;
    path[0]=0;
    if(drv==1)scat(path,"A:\\"); else if(drv==3)scat(path,"C:\\");
    scat(path,name);
    h=file_open_path(path,2,ah==0x16,ah==0x16);
    if(h<0){ r->ax=0xff; return; }
    pokeb(seg,fcb+24,(u8)h);
    pokew(seg,fcb+14,128); /* record size */
    pokew(seg,fcb+16,(u16)handles[h].size);
    pokew(seg,fcb+18,(u16)(handles[h].size>>16));
    r->ax=0; return;
  }
  { int h=peekb(seg,fcb+24);
    if(h>=MAX_HANDLES||!handles[h].used){ r->ax=0xff; return; }
    if(ah==0x10){ handle_close(h); r->ax=0; return; }
    if(ah==0x14||ah==0x15||ah==0x21||ah==0x22||ah==0x27||ah==0x28){
      u16 recsize=peekw(seg,fcb+14);
      u32 rec;
      int count=1;
      if(!recsize)recsize=128;
      if(ah==0x21||ah==0x22) rec=peekw(seg,fcb+33)|((u32)peekb(seg,fcb+35)<<16);
      else rec=peekw(seg,fcb+32);
      if(ah==0x27||ah==0x28) count=r->cx;
      handles[h].pos=rec*recsize;
      if(ah==0x14||ah==0x21||ah==0x27){
        int n=handle_read_far(h,dta_seg,dta_off,recsize*count);
        if(n<=0){ r->ax=1; return; }
        if(n<recsize*count){
          far_memset(dta_seg,dta_off+n,0,recsize*count-n);
          r->ax=3;
        } else r->ax=0;
        if(ah==0x27) r->cx=(n+recsize-1)/recsize;
      } else {
        int n=handle_write_far(h,dta_seg,dta_off,recsize*count);
        r->ax=(n<recsize*count)?1:0;
      }
      rec+=count;
      if(ah==0x21||ah==0x22||ah==0x27||ah==0x28){
        pokew(seg,fcb+33,(u16)rec); pokeb(seg,fcb+35,(u8)(rec>>16));
      }
      pokew(seg,fcb+32,(u16)rec);
      return;
    }
    if(ah==0x23){ /* file size */
      struct PathRes pr; u8 ent[32];
      char path[24]; path[0]=0;
      if(drv==1)scat(path,"A:\\"); else if(drv==3)scat(path,"C:\\");
      scat(path,name);
      if(resolve_path(path,&pr,0)||dir_find(pr.drv,pr.parent,pr.name,ent)<0){
        r->ax=0xff; return;
      }
      { u16 recsize=peekw(seg,fcb+14); u32 recs;
        if(!recsize)recsize=128;
        recs=(rd32(ent+28)+recsize-1)/recsize;
        pokew(seg,fcb+33,(u16)recs); pokeb(seg,fcb+35,(u8)(recs>>16));
      }
      r->ax=0; return;
    }
    r->ax=0xff;
  }
}
static void drive_raw_prepare(int drv){
  struct Drive*d=&drives[drv];
  if(d->present)return;
  if(drive_mount(drv)==0)return;
  /* no filesystem (blank disk): allow raw access with BIOS geometry */
  if(drv==0){d->bios_drive=0;d->is_hd=0;d->spt=9;d->heads=2;}
  else{
    struct Regs r;memset(&r,0,sizeof(r));
    r.ax=0x0800;r.dx=0x0080;bios_int(0x13,&r);
    d->bios_drive=0x80;d->is_hd=1;
    d->heads=(r.dx>>8)+1;d->spt=r.cx&0x3f;
    if(!d->spt)d->spt=63;
    if(!d->heads)d->heads=16;
  }
  d->present=1;
}
void int25_dispatch(struct Regs*r){
  int d=r->ax&0xff; int drv=(d==0||d==1)?0:1;
  u32 lba=r->dx; int count=r->cx; int i;
  drive_raw_prepare(drv);
  for(i=0;i<count;i++){
    if(disk_read(drv,lba+i,r->ds,r->bx+i*512)){ set_error(r,0x0101); return; }
  }
  clear_error(r);
}
void int26_dispatch(struct Regs*r){
  int d=r->ax&0xff; int drv=(d==0||d==1)?0:1;
  u32 lba=r->dx; int count=r->cx; int i;
  drive_raw_prepare(drv);
  for(i=0;i<count;i++){
    if(disk_write(drv,lba+i,r->ds,r->bx+i*512)){ set_error(r,0x0101); return; }
  }
  if(fat_buf_drive==drv) fat_buf_lba=0xffffffffUL;
  if(dir_buf_drive==drv) dir_buf_lba=0xffffffffUL;
  clear_error(r);
}

/* ---------- shell ---------- */
static char history[8][128];
static int hist_count=0,hist_pos=0;
static void print_prompt(void){
  char*p=env_get("PROMPT");
  if(!p)p="$P$G";
  while(*p){
    if(*p=='$'&&p[1]){
      p++;
      switch(upc(*p)){
        case 'P': kprintf("%c:%s",cur_drive==0?'A':'C',drives[cur_drive].curdir); break;
        case 'G': kputc('>'); break;
        case 'L': kputc('<'); break;
        case 'Q': kputc('='); break;
        case 'N': kputc(cur_drive==0?'A':'C'); break;
        case 'D': {int y,mo,d,h,mi,s;get_datetime(&y,&mo,&d,&h,&mi,&s);
                   kprintf("%02d/%02d/%04d",d,mo,y); break;}
        case 'T': {int y,mo,d,h,mi,s;get_datetime(&y,&mo,&d,&h,&mi,&s);
                   kprintf("%02d:%02d:%02d",h,mi,s); break;}
        case '$': kputc('$'); break;
        case '_': kputc('\n'); break;
        default: kputc(*p); break;
      }
      p++;
    } else kputc(*p++);
  }
}
static void read_line(char*buf,int max){
  int n=0; int hpos=hist_count;
  buf[0]=0;
  for(;;){
    int k=bios_getkey(); char c=(char)k; int scan=k>>8;
    if(c==13){ kputc('\n'); break; }
    if(c==3){ kputs("^C\n"); n=0; buf[0]=0; return; }
    if(c==8||scan==0x0e){
      if(n>0){ n--; buf[n]=0; con_raw_putc(8);con_raw_putc(' ');con_raw_putc(8); }
      continue;
    }
    if(c==0||c==0xe0){
      if(scan==0x48||scan==0x50){ /* up/down history */
        if(scan==0x48&&hpos>0)hpos--;
        if(scan==0x50&&hpos<hist_count)hpos++;
        while(n>0){ n--; con_raw_putc(8);con_raw_putc(' ');con_raw_putc(8); }
        if(hpos<hist_count) scopy(buf,history[hpos%8]);
        else buf[0]=0;
        n=slen(buf); kputs(buf);
      }
      continue;
    }
    if(c>=32&&n<max-1){ buf[n++]=c; buf[n]=0; con_raw_putc(c); }
  }
  buf[n]=0;
  if(n>0){
    scopy(history[hist_count%8],buf);
    hist_count++;
  }
}
/* tokenise: returns pointer past token, token in out (quotes stripped) */
static const char* next_token(const char*p,char*out,int max){
  int i=0;
  while(*p==' '||*p=='\t')p++;
  if(*p=='"'){
    p++;
    while(*p&&*p!='"'){ if(i<max-1)out[i++]=*p; p++; }
    if(*p=='"')p++;
  } else {
    while(*p&&*p!=' '&&*p!='\t'){ if(i<max-1)out[i++]=*p; p++; }
  }
  out[i]=0;
  return p;
}
static int has_switch(const char*args,char sw){
  while(*args){
    if(*args=='/'&&upc(args[1])==sw) return 1;
    args++;
  }
  return 0;
}
static void strip_switches(char*args){
  char*p=args,*o=args;
  while(*p){
    if(*p=='/'&&p[1]&&p[1]!=' '){
      p+=2;
      while(*p&&*p!=' ')p++;
      continue;
    }
    *o++=*p++;
  }
  *o=0;
}
static void print_dir_entry(u8*ent,int wide){
  char nm[16]; format_83(ent,nm);
  if(wide){ kprintf("%-14s",nm); return; }
  if(ent[11]&0x10) kprintf("%-13s <DIR>      ",nm);
  else kprintf("%-13s %10lu ",nm,rd32(ent+28));
  { unsigned d=rd16(ent+24),t=rd16(ent+22);
    kprintf("%02d/%02d/%04d %02d:%02d\n",d&31,(d>>5)&15,((d>>9)&127)+1980,
            t>>11,(t>>5)&63);
  }
}
static int cmd_dir(const char*args){
  char path[80]; char pat[11];
  struct PathRes pr; u16 idx=0; int wide=has_switch(args,'W');
  int all=has_switch(args,'A');
  long total=0; int files=0,dirs=0,col=0;
  char clean[128]; scopy(clean,args); strip_switches(clean);
  next_token(clean,path,sizeof(path));
  if(path[0]==0){
    pr.drv=cur_drive; pr.parent=drives[cur_drive].curdir_cluster;
    memcpy(pat,"???????????",11);
    scopy(pr.full,drives[cur_drive].curdir);
  } else if(resolve_path(path,&pr,1)==0&&pr.name[0]==0){
    memcpy(pat,"???????????",11);
  } else if(resolve_path(path,&pr,0)==0){
    if(make_83(pr.name,pat,1)){ kputs("Invalid name\n"); return 1; }
  } else { kputs("Path not found\n"); return 1; }
  kprintf(" Volume in drive %c is %s\n Directory of %c:%s\n\n",
          pr.drv==0?'A':'C',drives[pr.drv].label,
          pr.drv==0?'A':'C',pr.full);
  for(;;){
    u8 ent[32]; int r=dir_get(pr.drv,pr.parent,idx,ent);
    if(r<=0||ent[0]==0) break;
    idx++;
    if(ent[0]==0xe5) continue;
    if((ent[11]&0x08)) continue;
    if(!all&&((ent[11]&0x02)||(ent[11]&0x04))) continue;
    if(!name_match(pat,ent)) continue;
    print_dir_entry(ent,wide);
    if(wide){ col++; if(col>=5){kputc('\n');col=0;} }
    if(ent[11]&0x10) dirs++; else { files++; total+=rd32(ent+28); }
  }
  if(wide&&col)kputc('\n');
  kprintf("%8d file(s) %12ld bytes\n%8d dir(s)  %12lu bytes free\n",
          files,total,dirs,free_clusters(pr.drv)*(u32)drives[pr.drv].spc*512);
  return 0;
}
static int copy_file(const char*src,const char*dst,int quiet){
  int hs,hd,n; static char buf[4096];
  hs=file_open_path(src,0,0,0);
  if(hs<0){ if(!quiet)kprintf("File not found - %s\n",src); return 1; }
  hd=file_open_path(dst,2,1,1);
  if(hd<0){ handle_close(hs); if(!quiet)kprintf("Cannot create - %s\n",dst); return 1; }
  while((n=handle_read(hs,buf,sizeof(buf)))>0){
    if(handle_write(hd,buf,n)<n){ kputs("Disk full\n"); break; }
  }
  handle_close(hs); handle_close(hd);
  return 0;
}
static int cmd_copy(const char*args){
  char src[80],dst[80]; const char*p=args;
  int quiet=has_switch(args,'Y');
  char clean[160]; scopy(clean,args); strip_switches(clean); p=clean;
  p=next_token(p,src,sizeof(src));
  p=next_token(p,dst,sizeof(dst));
  if(!src[0]||!dst[0]){ kputs("Syntax: COPY source dest\n"); return 1; }
  /* wildcard source or dest is a directory */
  if(strchr_(src,'*')||strchr_(src,'?')){
    struct PathRes pr; char pat[11]; u16 idx=0; int count=0;
    if(resolve_path(src,&pr,0)){ kputs("Path not found\n"); return 1; }
    make_83(pr.name,pat,1);
    for(;;){
      u8 ent[32]; int r=dir_get(pr.drv,pr.parent,idx,ent);
      char sname[16],spath[96],dpath[96];
      if(r<=0||ent[0]==0)break;
      idx++;
      if(ent[0]==0xe5||(ent[11]&0x18))continue;
      if(!name_match(pat,ent))continue;
      format_83(ent,sname);
      spath[0]=0;
      if(pr.full[0]){ /* rebuild source dir from full minus name */
        int l=slen(pr.full);
        scopy(spath,pr.full);
        while(l>0&&spath[l-1]!='\\')spath[--l]=0;
      }
      scat(spath,sname);
      scopy(dpath,dst);
      if(dpath[slen(dpath)-1]!='\\')scat(dpath,"\\");
      scat(dpath,sname);
      if(copy_file(spath,dpath,quiet)==0){ count++; if(!quiet)kprintf("%s\n",sname); }
    }
    kprintf("%8d file(s) copied\n",count);
    return count?0:1;
  }
  { struct PathRes pr;
    if(resolve_path(dst,&pr,1)==0&&pr.name[0]==0){
      char dpath[96]; const char*base=src; const char*q=src;
      while(*q){ if(*q=='\\'||*q=='/')base=q+1; q++; }
      scopy(dpath,dst);
      if(dpath[slen(dpath)-1]!='\\')scat(dpath,"\\");
      scat(dpath,base);
      if(copy_file(src,dpath,quiet)==0){ kputs("        1 file(s) copied\n"); return 0; }
      return 1;
    }
  }
  if(copy_file(src,dst,quiet)==0){ kputs("        1 file(s) copied\n"); return 0; }
  return 1;
}
static int cmd_type(const char*args){
  char path[80]; int h,n; static char buf[1024];
  next_token(args,path,sizeof(path));
  h=file_open_path(path,0,0,0);
  if(h<0){ kprintf("File not found - %s\n",path); return 1; }
  while((n=handle_read(h,buf,sizeof(buf)))>0){
    int i; for(i=0;i<n;i++){ if(buf[i]==26)goto done; kputc(buf[i]); }
  }
done:
  handle_close(h);
  kputc('\n');
  return 0;
}
static int cmd_del(const char*args){
  char path[80]; int quiet=has_switch(args,'Q')||has_switch(args,'Y');
  char clean[128]; scopy(clean,args); strip_switches(clean);
  next_token(clean,path,sizeof(path));
  if(strchr_(path,'*')||strchr_(path,'?')){
    struct PathRes pr; char pat[11]; u16 idx=0; int count=0;
    if(resolve_path(path,&pr,0)){ kputs("Path not found\n"); return 1; }
    make_83(pr.name,pat,1);
    if(!quiet){
      kprintf("Delete all files in %s? (Y/N) ",pr.full);
      { int k=bios_getkey(); kputc((char)k); kputc('\n');
        if(upc((char)k)!='Y') return 0; }
    }
    for(;;){
      u8 ent[32]; int r=dir_get(pr.drv,pr.parent,idx,ent);
      if(r<=0||ent[0]==0)break;
      idx++;
      if(ent[0]==0xe5||(ent[11]&0x18))continue;
      if(!name_match(pat,ent))continue;
      cluster_free_chain(pr.drv,rd16(ent+26));
      ent[0]=0xe5;
      dir_put(pr.drv,pr.parent,idx-1,ent);
      count++;
    }
    return count?0:1;
  }
  if(delete_path(path)){ kprintf("File not found - %s\n",path); return 1; }
  return 0;
}
static const char*help_text=
"AMDos 1.0 commands:\n"
" DIR [path] [/W] [/A]   COPY src dst    DEL file        REN old new\n"
" MD dir   RD dir        CD [dir]        TYPE file       CLS\n"
" VER      DATE [d/m/y]  TIME [h:m:s]    VOL [drive:]    LABEL [drive:] [name]\n"
" MEM      CHKDSK [drv:] FORMAT drv:     SYS drv:        FDISK\n"
" EDIT file              ATTRIB [+/-RHS] file            TREE [path]\n"
" FIND \"text\" file       SORT            FC file1 file2  MORE\n"
" SET [var[=val]]        PATH [dirs]     PROMPT [text]   ECHO [text|ON|OFF]\n"
" PAUSE    REM           GOTO label      IF cond cmd     FOR %%v IN (set) DO cmd\n"
" CALL batch             SHIFT           EXIT            HELP\n"
" AMDESK   start desktop DESKTOP         start desktop   REBOOT\n";

static int last_exit=0;
static int shell_exit=0;
/* batch state */
struct Batch { int active; u16 seg; int pos; char args[10][64];
               int argcount; int echo; char name[64]; };
static struct Batch batch_stack[3];
static int batch_depth=0;

static int find_external(const char*name,char*outpath){
  /* search current dir then PATH for NAME.COM/.EXE/.BAT */
  static const char*exts[3]={".COM",".EXE",".BAT"};
  char cand[96]; int i;
  const char*path=env_get("PATH");
  /* explicit path? */
  if(strchr_(name,'\\')||strchr_(name,'/')||name[1]==':'){
    struct PathRes pr; u8 ent[32];
    if(strchr_(name,'.')){
      if(resolve_path(name,&pr,0)==0&&dir_find(pr.drv,pr.parent,pr.name,ent)>=0){
        scopy(outpath,name); return 0;
      }
      return -1;
    }
    for(i=0;i<3;i++){
      scopy(cand,name); scat(cand,exts[i]);
      if(resolve_path(cand,&pr,0)==0&&dir_find(pr.drv,pr.parent,pr.name,ent)>=0){
        scopy(outpath,cand); return 0;
      }
    }
    return -1;
  }
  for(i=-1;i<8;i++){
    char dir[64];
    if(i<0){ scopy(dir,""); }
    else {
      const char*p=path; int seg=0,o=0;
      if(!p) break;
      while(*p&&seg<i){ if(*p==';')seg++; p++; }
      if(seg<i) break;
      while(*p&&*p!=';'&&o<60) dir[o++]=*p++;
      dir[o]=0;
      if(o==0) continue;
    }
    { int e;
      for(e=0;e<3;e++){
        struct PathRes pr; u8 ent[32];
        cand[0]=0;
        if(dir[0]){ scat(cand,dir); if(cand[slen(cand)-1]!='\\')scat(cand,"\\"); }
        scat(cand,name);
        if(!strchr_(name,'.')) scat(cand,exts[e]);
        if(resolve_path(cand,&pr,0)==0&&dir_find(pr.drv,pr.parent,pr.name,ent)>=0){
          scopy(outpath,cand); return 0;
        }
        if(strchr_(name,'.')) break;
      }
    }
  }
  return -1;
}
static int is_batch_file(const char*path){
  int l=slen(path);
  return l>4&&sicmp(path+l-4,".BAT")==0;
}
static int run_batch(const char*path,const char*args);
static int dispatch_command(char*line);

static void expand_vars(const char*in,char*out,int max,struct Batch*b){
  int o=0,i=0;
  while(in[i]&&o<max-1){
    if(in[i]=='%'&&in[i+1]){
      char n=in[i+1];
      if(n=='%'){ out[o++]='%'; i+=2; continue; }
      if(n>='0'&&n<='9'&&b){
        int a=n-'0';
        const char*v=(a<b->argcount)?b->args[a]:"";
        while(*v&&o<max-1)out[o++]=*v++;
        i+=2; continue;
      }
      if(n=='*'&&b){
        int a;
        for(a=1;a<b->argcount;a++){
          const char*v=b->args[a];
          if(a>1&&o<max-1)out[o++]=' ';
          while(*v&&o<max-1)out[o++]=*v++;
        }
        i+=2; continue;
      }
      { char name[32]; int j=0;
        i++;
        while(in[i]&&in[i]!='%'&&j<31)name[j++]=in[i++];
        name[j]=0;
        if(in[i]=='%')i++;
        if(sicmp(name,"ERRORLEVEL")==0){
          char num[8]; int v=last_exit,k=0;
          if(v==0)num[k++]='0';
          { char rev[8];int m=0; while(v){rev[m++]='0'+v%10;v/=10;}
            while(m)num[k++]=rev[--m]; }
          num[k]=0;
          { const char*v=num; while(*v&&o<max-1)out[o++]=*v++; }
        } else {
          const char*v=env_get(name);
          if(v) while(*v&&o<max-1)out[o++]=*v++;
        }
        continue;
      }
    }
    out[o++]=in[i++];
  }
  out[o]=0;
}
static int run_batch(const char*path,const char*args){
  struct Batch*b; int h,n;
  const char*p=args; int a;
  if(batch_depth>=3){ kputs("Batch nesting too deep\n"); return 1; }
  b=&batch_stack[batch_depth];
  h=file_open_path(path,0,0,0);
  if(h<0){ kprintf("File not found - %s\n",path); return 1; }
  b->seg=0x2000+batch_depth*0x100;
  n=handle_read_far(h,b->seg,0,4095);
  handle_close(h);
  if(n<0)n=0;
  pokeb(b->seg,n,0);
  b->pos=0; b->active=1; b->echo=echo_on;
  scopy(b->name,path);
  scopy(b->args[0],path);
  b->argcount=1;
  for(a=1;a<10;a++){
    char tok[64];
    p=next_token(p,tok,sizeof(tok));
    if(!tok[0])break;
    scopy(b->args[a],tok);
    b->argcount=a+1;
  }
  batch_depth++;
  while(b->active){
    char raw[256],line[256]; int li=0;
    if(peekb(b->seg,b->pos)==0) break;
    while(peekb(b->seg,b->pos)&&peekb(b->seg,b->pos)!='\n'&&li<250){
      char c=(char)peekb(b->seg,b->pos++);
      if(c!='\r') raw[li++]=c;
    }
    if(peekb(b->seg,b->pos)=='\n')b->pos++;
    raw[li]=0;
    expand_vars(raw,line,sizeof(line),b);
    { char*t=line; int quiet=0;
      while(*t==' '||*t=='\t')t++;
      if(*t=='@'){quiet=1;t++;}
      if(*t==0) continue;
      if(b->echo&&echo_on&&!quiet){
        print_prompt(); kputs(t); kputc('\n');
      }
      if(*t==':') continue; /* label */
      last_exit=dispatch_command(t);
      if(shell_exit) break;
    }
  }
  batch_depth--;
  b->active=0;
  return last_exit;
}
static int batch_goto(const char*label){
  struct Batch*b=&batch_stack[batch_depth-1];
  int pos=0;
  while(peekb(b->seg,pos)){
    int start=pos; char line[128]; int li=0;
    while(peekb(b->seg,pos)&&peekb(b->seg,pos)!='\n'){
      if(li<120&&peekb(b->seg,pos)!='\r')line[li++]=(char)peekb(b->seg,pos);
      pos++;
    }
    if(peekb(b->seg,pos)=='\n')pos++;
    line[li]=0;
    { char*t=line;
      while(*t==' '||*t=='\t'||*t=='@')t++;
      if(*t==':'){
        char name[32]; next_token(t+1,name,sizeof(name));
        if(sicmp(name,label)==0){ b->pos=pos; return 0; }
      }
    }
    (void)start;
  }
  kprintf("Label not found - %s\n",label);
  b->active=0;
  return 1;
}
static int cmd_if(const char*args){
  const char*p=args; int negate=0; char tok[80];
  p=next_token(p,tok,sizeof(tok));
  if(sicmp(tok,"NOT")==0){ negate=1; p=next_token(p,tok,sizeof(tok)); }
  if(sicmp(tok,"EXIST")==0){
    char path[80]; struct PathRes pr; u8 ent[32]; int exists;
    p=next_token(p,path,sizeof(path));
    exists=(resolve_path(path,&pr,0)==0&&dir_find(pr.drv,pr.parent,pr.name,ent)>=0)||
           (resolve_path(path,&pr,1)==0);
    if(exists!=negate){
      char cmd[200]; scopy(cmd,p);
      while(cmd[0]==' ')memcpy(cmd,cmd+1,slen(cmd));
      return dispatch_command(cmd);
    }
    return 0;
  }
  if(sicmp(tok,"ERRORLEVEL")==0){
    char num[16]; int v;
    p=next_token(p,num,sizeof(num));
    v=atoi_(num);
    if((last_exit>=v)!=negate){
      char cmd[200]; scopy(cmd,p);
      while(cmd[0]==' ')memcpy(cmd,cmd+1,slen(cmd));
      return dispatch_command(cmd);
    }
    return 0;
  }
  /* string comparison a==b */
  { char left[80],right[80]; const char*q;
    scopy(left,tok);
    q=p; while(*q==' ')q++;
    if(q[0]=='='&&q[1]=='='){
      q+=2;
      q=next_token(q,right,sizeof(right));
      if((sicmp(left,right)==0)!=negate){
        char cmd[200]; scopy(cmd,q);
        while(cmd[0]==' ')memcpy(cmd,cmd+1,slen(cmd));
        return dispatch_command(cmd);
      }
      return 0;
    }
  }
  kputs("Syntax: IF [NOT] EXIST file command\n");
  return 1;
}
static int cmd_for(const char*args){
  /* FOR %v IN (set) DO command */
  const char*p=args; char var[8],tok[16];
  char set[256]; char cmd[200];
  p=next_token(p,var,sizeof(var));
  p=next_token(p,tok,sizeof(tok));
  if(sicmp(tok,"IN")!=0){ kputs("Syntax: FOR %%v IN (set) DO command\n"); return 1; }
  while(*p==' ')p++;
  if(*p!='('){ kputs("Syntax: FOR %%v IN (set) DO command\n"); return 1; }
  p++;
  { int i=0;
    while(*p&&*p!=')'&&i<250)set[i++]=*p++;
    set[i]=0;
    if(*p==')')p++;
  }
  p=next_token(p,tok,sizeof(tok));
  if(sicmp(tok,"DO")!=0){ kputs("Syntax: FOR %%v IN (set) DO command\n"); return 1; }
  while(*p==' ')p++;
  scopy(cmd,p);
  { const char*s=set; char item[80];
    for(;;){
      s=next_token(s,item,sizeof(item));
      if(!item[0])break;
      /* substitute %v / %%v */
      { char line[256]; int o=0,i=0;
        while(cmd[i]&&o<250){
          if(cmd[i]=='%'&&(cmd[i+1]==var[1]||(cmd[i+1]=='%'&&cmd[i+2]==var[1]))){
            const char*v=item;
            while(*v&&o<250)line[o++]=*v++;
            i+=(cmd[i+1]=='%')?3:2;
          } else line[o++]=cmd[i++];
        }
        line[o]=0;
        last_exit=dispatch_command(line);
      }
    }
  }
  return last_exit;
}
static int dispatch_command(char*line){
  char cmd[32]; const char*args;
  char *p=line;
  while(*p==' '||*p=='\t')p++;
  if(*p==0) return last_exit;
  if(*p=='@')p++;
  args=next_token(p,cmd,sizeof(cmd));
  while(*args==' '||*args=='\t')args++;
  /* MS-DOS glued forms: CD\path, CD.., CD., MD\dir, DIR\path
     (backslash/dot act as separators after these commands) */
  { static const char*glue[]={"CD","CHDIR","MD","MKDIR","RD","RMDIR",
      "DIR","TYPE","DEL","ERASE",0};
    static char glued_args[96];
    int gi;
    for(gi=0;glue[gi];gi++){
      int gl=slen(glue[gi]);
      if(snicmp(cmd,glue[gi],gl)==0&&
         ((cmd[gl]=='\\'&&cmd[gl+1]!=0)||
          ((gi<2)&&(sicmp(cmd+gl,"..")==0||sicmp(cmd+gl,".")==0)))){
        scopy(glued_args,cmd+gl);
        if(args[0]){scat(glued_args," ");scat(glued_args,args);}
        cmd[gl]=0;
        args=glued_args;
        break;
      }
    }
  }
  /* drive change X: */
  if(cmd[1]==':'&&cmd[2]==0){
    char c=upc(cmd[0]);
    if(c=='A'||c=='B'){ if(drive_mount(0)==0){cur_drive=0;return 0;} }
    if(c=='C'){ if(drive_mount(1)==0){cur_drive=1;return 0;}
      kputs("Drive C: not ready\n"); return 1; }
    kputs("Invalid drive\n"); return 1;
  }
  /* strip extension for internal matching */
  { char base[32]; int i;
    scopy(base,cmd);
    for(i=0;base[i];i++) if(base[i]=='.'){base[i]=0;break;}
    if(sicmp(base,"DIR")==0) return cmd_dir(args);
    if(sicmp(base,"COPY")==0) return cmd_copy(args);
    if(sicmp(base,"TYPE")==0) return cmd_type(args);
    if(sicmp(base,"DEL")==0||sicmp(base,"ERASE")==0) return cmd_del(args);
    if(sicmp(base,"CLS")==0){
      struct Regs r; memset(&r,0,sizeof(r));
      r.ax=0x0600; r.bx=0x0700; r.cx=0; r.dx=0x184f; bios_int(0x10,&r);
      memset(&r,0,sizeof(r)); r.ax=0x0200; r.bx=0; r.dx=0; bios_int(0x10,&r);
      return 0;
    }
    if(sicmp(base,"VER")==0){
      kputs("\nAMDos 1.0 - the DOS underneath AMDesk 1.0\n");
      kputs("AMDesk 1.0 by Steve O'Doherty - Retro Systems Ireland (C) 2026\n");
      kputs("Open source software - GNU GPLv3. DOS-compatible, clean-room.\n");
      return 0;
    }
    if(sicmp(base,"HELP")==0){ kputs(help_text); return 0; }
    if(sicmp(base,"ECHO")==0){
      if(sicmp(args,"ON")==0){echo_on=1;return 0;}
      if(sicmp(args,"OFF")==0){echo_on=0;return 0;}
      if(args[0]==0){ kprintf("ECHO is %s\n",echo_on?"on":"off"); return 0; }
      kputs(args); kputc('\n'); return 0;
    }
    if(sicmp(base,"REM")==0) return 0;
    if(sicmp(base,"PAUSE")==0){
      if(args[0])kputs(args); else kputs("Press any key to continue . . .");
      bios_getkey(); kputc('\n'); return 0;
    }
    if(sicmp(base,"CD")==0||sicmp(base,"CHDIR")==0){
      char path[80]; struct PathRes pr;
      next_token(args,path,sizeof(path));
      if(path[0]==0){
        kprintf("%c:%s\n",cur_drive==0?'A':'C',drives[cur_drive].curdir);
        return 0;
      }
      if(resolve_path(path,&pr,1)==0){
        cur_drive=pr.drv;
        drives[pr.drv].curdir_cluster=pr.parent;
        scopy(drives[pr.drv].curdir,pr.full);
        return 0;
      }
      kputs("Path not found\n"); return 1;
    }
    if(sicmp(base,"MD")==0||sicmp(base,"MKDIR")==0){
      char path[80]; next_token(args,path,sizeof(path));
      if(mkdir_path(path)){kputs("Cannot create directory\n");return 1;}
      return 0;
    }
    if(sicmp(base,"RD")==0||sicmp(base,"RMDIR")==0){
      char path[80]; next_token(args,path,sizeof(path));
      if(rmdir_path(path)){kputs("Cannot remove directory\n");return 1;}
      return 0;
    }
    if(sicmp(base,"REN")==0||sicmp(base,"RENAME")==0){
      char a[80],b[80]; const char*q=args;
      q=next_token(q,a,sizeof(a)); next_token(q,b,sizeof(b));
      if(rename_path(a,b)){kputs("Cannot rename\n");return 1;}
      return 0;
    }
    if(sicmp(base,"DATE")==0){
      int y,mo,d,h,mi,s; get_datetime(&y,&mo,&d,&h,&mi,&s);
      if(args[0]){
        int dd,mm,yy;
        dd=atoi_(args);
        { const char*q=strchr_(args,'/'); if(!q)q=strchr_(args,'-');
          if(q){ mm=atoi_(q+1); q=strchr_(q+1,'/');
            if(!q)q=strchr_(args,'-');
            yy=q?atoi_(q+1):y;
            if(yy<100)yy+=2000;
            set_date(yy,mm,dd); return 0;
          }
        }
        kputs("Syntax: DATE dd/mm/yyyy\n"); return 1;
      }
      { static const char*dn[]={"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
        kprintf("Current date is %s %02d/%02d/%04d\n",dn[day_of_week(y,mo,d)],d,mo,y); }
      return 0;
    }
    if(sicmp(base,"TIME")==0){
      int y,mo,d,h,mi,s; get_datetime(&y,&mo,&d,&h,&mi,&s);
      if(args[0]){
        int hh=atoi_(args); const char*q=strchr_(args,':');
        int mm=q?atoi_(q+1):0; int ss=0;
        if(q){ const char*q2=strchr_(q+1,':'); if(q2)ss=atoi_(q2+1); }
        set_time(hh,mm,ss); return 0;
      }
      kprintf("Current time is %02d:%02d:%02d\n",h,mi,s);
      return 0;
    }
    if(sicmp(base,"VOL")==0){
      int drv=cur_drive;
      if(args[0]&&args[1]==':') drv=(upc(args[0])=='C')?1:0;
      if(!drives[drv].present&&drive_mount(drv)){kputs("Drive not ready\n");return 1;}
      kprintf(" Volume in drive %c is %s\n Volume Serial Number is %04X-%04X\n",
        drv==0?'A':'C',drives[drv].label,
        (u16)(drives[drv].serial>>16),(u16)drives[drv].serial);
      return 0;
    }
    if(sicmp(base,"SET")==0){
      if(args[0]==0){
        char*p2=master_env;
        while(*p2){ kputs(p2); kputc('\n'); p2+=slen(p2)+1; }
        return 0;
      }
      { char name[32]; const char*eq=strchr_(args,'=');
        if(!eq){ char*v=env_get(args);
          if(v)kprintf("%s=%s\n",args,v); else kputs("Not defined\n");
          return v?0:1; }
        { int nl=(int)(eq-args); if(nl>31)nl=31;
          memcpy(name,args,nl); name[nl]=0;
          env_set(name,eq+1);
        }
      }
      return 0;
    }
    if(sicmp(base,"PATH")==0){
      if(args[0]==0){ char*v=env_get("PATH");
        kprintf("PATH=%s\n",v?v:""); return 0; }
      env_set("PATH",args); return 0;
    }
    if(sicmp(base,"PROMPT")==0){
      if(args[0]==0) env_set("PROMPT","$P$G");
      else env_set("PROMPT",args);
      return 0;
    }
    if(sicmp(base,"GOTO")==0){
      char label[32]; next_token(args,label,sizeof(label));
      if(batch_depth==0){kputs("GOTO only in batch file\n");return 1;}
      return batch_goto(label);
    }
    if(sicmp(base,"IF")==0) return cmd_if(args);
    if(sicmp(base,"FOR")==0) return cmd_for(args);
    if(sicmp(base,"CALL")==0){
      char path[80],full[96]; const char*q=args;
      q=next_token(q,path,sizeof(path));
      if(find_external(path,full)==0&&is_batch_file(full))
        return run_batch(full,q);
      { char line2[200]; scopy(line2,path); scat(line2," "); scat(line2,q);
        return dispatch_command(line2); }
    }
    if(sicmp(base,"SHIFT")==0){
      if(batch_depth>0){
        struct Batch*b=&batch_stack[batch_depth-1]; int i;
        for(i=1;i<b->argcount-1;i++) scopy(b->args[i],b->args[i+1]);
        if(b->argcount>1)b->argcount--;
      }
      return 0;
    }
    if(sicmp(base,"EXIT")==0){ shell_exit=1; return 0; }
    if(sicmp(base,"REBOOT")==0){
      kputs("Rebooting...\n");
      { struct Regs r; memset(&r,0,sizeof(r)); bios_int(0x19,&r); }
      return 0;
    }
    if(sicmp(base,"BREAK")==0||sicmp(base,"VERIFY")==0||sicmp(base,"CTTY")==0)
      return 0;
  }
  /* external program / batch */
  { char full[96];
    if(find_external(cmd,full)==0){
      if(is_batch_file(full)) return run_batch(full,args);
      { char tail[128];
        tail[0]=' '; scopy(tail+1,args);
        if(args[0]==0) tail[0]=0;
        { int rc=exec_program(full,tail);
          if(rc<0){ kprintf("Cannot run %s (error %d)\n",full,-rc); return 1; }
          return rc;
        }
      }
    }
  }
  kprintf("Bad command or file name - %s\n",cmd);
  return 1;
}
/* run a command line with redirection and pipes */
int run_command_line(char*line){
  char *pipe=strchr_(line,'|');
  char *gt,*lt;
  int saved_out=stdout_handle,saved_in=stdin_handle;
  int rc;
  if(pipe){
    char left[200],right[200];
    int h;
    *pipe=0;
    scopy(left,line); scopy(right,pipe+1);
    h=file_open_path("C:\\AMDESK\\PIPE.TMP",2,1,1);
    if(h<0) h=file_open_path("A:\\PIPE.TMP",2,1,1);
    if(h<0){ kputs("Cannot create pipe\n"); return 1; }
    stdout_handle=h;
    rc=run_command_line(left);
    stdout_handle=saved_out;
    handle_close(h);
    h=file_open_path("C:\\AMDESK\\PIPE.TMP",0,0,0);
    if(h<0) h=file_open_path("A:\\PIPE.TMP",0,0,0);
    stdin_handle=h;
    rc=run_command_line(right);
    stdin_handle=saved_in;
    if(h>=0)handle_close(h);
    return rc;
  }
  gt=strchr_(line,'>');
  lt=strchr_(line,'<');
  if(gt){
    char file[80]; int append=(gt[1]=='>');
    const char*p=gt+(append?2:1);
    int h;
    next_token(p,file,sizeof(file));
    *gt=0;
    h=file_open_path(file,2,1,!append);
    if(h>=0){
      if(append) handles[h].pos=handles[h].size;
      stdout_handle=h;
    }
  }
  if(lt){
    char file[80]; int h;
    next_token(lt+1,file,sizeof(file));
    *lt=0;
    h=file_open_path(file,0,0,0);
    if(h>=0) stdin_handle=h;
    else kprintf("File not found - %s\n",file);
  }
  rc=dispatch_command(line);
  if(stdout_handle!=saved_out){ handle_close(stdout_handle); stdout_handle=saved_out; }
  if(stdin_handle!=saved_in){ handle_close(stdin_handle); stdin_handle=saved_in; }
  last_exit=rc;
  return rc;
}
void shell_run(void){
  char line[200];
  shell_exit=0;
  while(!shell_exit){
    print_prompt();
    read_line(line,sizeof(line));
    if(line[0]) run_command_line(line);
  }
  shell_exit=0;
}
/* ---------- CONFIG.SYS / AUTOEXEC ---------- */
static void run_config(const char*path){
  int h=file_open_path(path,0,0,0);
  static char text[2048]; int n,pos=0;
  if(h<0) return;
  n=handle_read(h,text,sizeof(text)-1);
  handle_close(h);
  if(n<0)return;
  text[n]=0;
  while(text[pos]){
    char line[160]; int li=0;
    while(text[pos]&&text[pos]!='\n'&&li<150){
      if(text[pos]!='\r')line[li++]=text[pos];
      pos++;
    }
    if(text[pos]=='\n')pos++;
    line[li]=0;
    { char*p=line; char key[24]; const char*rest;
      while(*p==' ')p++;
      rest=next_token(p,key,sizeof(key));
      while(*rest==' '||*rest=='=')rest++;
      if(sicmp(key,"SHELL")==0){
        /* noted; shell is built in */
      } else if(sicmp(key,"DEVICE")==0||sicmp(key,"DEVICEHIGH")==0){
        kprintf("Loading driver %s\n",rest);
        /* drivers are built into AMDesk; accept and continue */
      } else if(sicmp(key,"SET")==0){
        char cmd[180]; scopy(cmd,"SET "); scat(cmd,rest);
        dispatch_command(cmd);
      } else if(sicmp(key,"BREAK")==0||sicmp(key,"BUFFERS")==0||
                sicmp(key,"FILES")==0||sicmp(key,"LASTDRIVE")==0||
                sicmp(key,"STACKS")==0||sicmp(key,"FCBS")==0||
                sicmp(key,"COUNTRY")==0||sicmp(key,"REM")==0){
        /* accepted, built-in values used */
      }
    }
  }
}
void kmain(void){
  int i;
  struct Regs r;
  /* Keep existing text mode (preserves MBR/VBR boot checkpoints
     on screen); only set mode 3 if not already in a text mode.
     On the PC-MD, BIOS maps mode 3 to mono text mode 7. */
  memset(&r,0,sizeof(r)); r.ax=0x0f00; bios_int(0x10,&r);
  if((r.ax&0xff)!=2&&(r.ax&0xff)!=3&&(r.ax&0xff)!=7){
    memset(&r,0,sizeof(r)); r.ax=0x0003; bios_int(0x10,&r);
  }
  for(i=0;i<MAX_HANDLES;i++) handles[i].used=0;
  handles[0].used=1; handles[0].is_console=1;
  handles[1].used=1; handles[1].is_console=2;
  handles[2].used=1; handles[2].is_console=3;
  handles[3].used=1; handles[3].is_console=4;
  handles[4].used=1; handles[4].is_console=5;
  master_env[0]=0; master_env[1]=0;
  env_set("COMSPEC","C:\\AMDESK\\COMMAND.COM");
  env_set("PATH","C:\\AMDESK;C:\\DOS;A:\\AMDESK;A:\\");
  env_set("PROMPT","$P$G");
  mem_init();
  shell_psp=mem_alloc(0x10,8);
  cur_psp=shell_psp;
  dta_seg=shell_psp; dta_off=0x80;
  kputs("\nAMDos 1.0 - the DOS underneath AMDesk 1.0\n");
  kputs("AMDesk 1.0 by Steve O'Doherty - Retro Systems Ireland (C) 2026\n");
  kputs("Open source software - GNU GPLv3. Clean-room DOS-compatible system.\n");
  kputs("Not affiliated with Amstrad, Microsoft or Digital Research.\n\n");
  kprintf("Boot drive %02X. Mounting drives...\n",boot_drive);
  if(boot_drive<0x80) drive_mount(0);
  /* Booted from C:: do not probe A: here - an empty floppy drive can
     stall some BIOSes; A: mounts on first use instead. */
  drive_mount(1);
  cur_drive=(boot_drive>=0x80&&drives[1].present)?1:0;
  if(drives[0].present) kprintf("Drive A: ready (%s)\n",drives[0].label);
  if(drives[1].present) kprintf("Drive C: ready (%s, %lu MB)\n",drives[1].label,
    drives[1].total_secs/2048);
  run_config(cur_drive==1?"C:\\CONFIG.SYS":"A:\\CONFIG.SYS");
  { char auto_path[32];
    scopy(auto_path,cur_drive==1?"C:\\AUTOEXEC.BAT":"A:\\AUTOEXEC.BAT");
    { struct PathRes pr; u8 ent[32];
      if(resolve_path(auto_path,&pr,0)==0&&dir_find(pr.drv,pr.parent,pr.name,ent)>=0){
        /* Safe fallback: hold Shift at boot to skip AUTOEXEC
           (e.g. desktop gives a blank screen) and land at the
           DOS prompt. Watch the BIOS shift flags for ~1 second
           so there is time to press it after the banner. */
        u32 t0=*(u32 __far*)0x0040006cUL; int skip=0; u32 guard=0;
        kputs("Starting AUTOEXEC.BAT - hold Shift to skip to AMDos prompt...\n");
        sti();
        while((*(u32 __far*)0x0040006cUL)-t0<36&&guard++<400000UL){
          struct Regs r; memset(&r,0,sizeof(r)); r.ax=0x0200;
          bios_int(0x16,&r);
          if(((r.ax&0xff)|(*(u8 __far*)0x00400017UL))&3){skip=1;break;}
        }
        if(skip) kputs("AUTOEXEC skipped (Shift held). AMDos prompt:\n");
        else run_batch(auto_path,"");
      }
    }
  }
  shell_run();
  /* shell exited: restart it (DOS never really exits) */
  for(;;) shell_run();
}
