/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Steve O'Doherty - Retro Systems Ireland */
#include "lib.h"
#pragma aux inp_aux = "in al,dx" "xor ah,ah" parm [dx] value [ax];
static int inp_aux(int port);
int inp_(int port){return inp_aux(port);}
#pragma aux outp_aux = "out dx,al" parm [dx] [ax];
static void outp_aux(int port,int v);
void outp_(int port,int v){outp_aux(port,v);}
#pragma aux my_ds_aux = "mov ax,ds" value [ax];
static u16 my_ds_aux(void);
u16 my_ds(void){return my_ds_aux();}
int upc(int c){ if(c>='a'&&c<='z')return c-32; return c; }
int slen(const char*s){int n=0;while(s[n])n++;return n;}
void scopy(char*d,const char*s){while((*d++=*s++));}
void scat(char*d,const char*s){while(*d)d++;while((*d++=*s++));}
int scmp(const char*a,const char*b){while(*a&&*a==*b){a++;b++;}return (u8)*a-(u8)*b;}
int sicmp(const char*a,const char*b){while(*a&&upc(*a)==upc(*b)){a++;b++;}return upc(*a)-upc(*b);}
int snicmp(const char*a,const char*b,int n){int i;for(i=0;i<n;i++){if(upc(a[i])!=upc(b[i]))return upc(a[i])-upc(b[i]);if(!a[i])return 0;}return 0;}
void *memcpy(void*d,const void*s,unsigned n){char*dd=d;const char*ss=s;while(n--)*dd++=*ss++;return d;}
void *memset(void*d,int v,unsigned n){char*dd=d;while(n--)*dd++=(char)v;return d;}
int memcmp(const void*a,const void*b,unsigned n){const u8*x=a,*y=b;while(n--){if(*x!=*y)return *x-*y;x++;y++;}return 0;}
char *strchr_(const char*s,int c){while(*s){if(*s==c)return (char*)s;s++;}return NULL;}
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
static struct Regs R;
static void regs_init(void){memset(&R,0,sizeof(R));R.ds=my_ds();R.es=my_ds();}
void putc_(char c){
  if(c=='\n'){putc_('\r');}
  regs_init();R.ax=0x0e00|(u8)c;R.bx=7;int10(&R);
}
void puts_(const char*s){while(*s)putc_(*s++);}
static void putnum(u32 v,int base,int width,char pad,int upper){
  char tmp[12];int i=0;
  if(v==0)tmp[i++]='0';
  while(v){int d=(int)(v%(u32)base);tmp[i++]=(char)(d<10?'0'+d:(upper?'A':'a')+d-10);v/=(u32)base;}
  while(width>i){putc_(pad);width--;}
  while(i>0)putc_(tmp[--i]);
}
void printf_(const char*fmt,...){
  u16*ap=(u16*)((char*)&fmt+2);const char*p=fmt;
  while(*p){
    if(*p!='%'){putc_(*p++);continue;}
    p++;
    {int width=0;char pad=' ';int lng=0;int left=0;
     if(*p=='-'){left=1;p++;}
     if(*p=='0'){pad='0';p++;}
     while(*p>='0'&&*p<='9'){width=width*10+(*p-'0');p++;}
     if(*p=='l'){lng=1;p++;}
     if(*p=='s'){const char*s=(const char*)*ap++;int l=slen(s);
       if(!left)while(width>l){putc_(' ');width--;}
       puts_(s);
       if(left)while(width>l){putc_(' ');width--;}}
     else if(*p=='c')putc_((char)*ap++);
     else if(*p=='d'||*p=='i'){s32 v;if(lng){v=*(s32*)ap;ap+=2;}else v=(s16)*ap++;
       if(v<0){putc_('-');v=-v;if(width)width--;}putnum((u32)v,10,width,pad,0);}
     else if(*p=='u'){u32 v;if(lng){v=*(u32*)ap;ap+=2;}else v=*ap++;putnum(v,10,width,pad,0);}
     else if(*p=='x'||*p=='X'){u32 v;if(lng){v=*(u32*)ap;ap+=2;}else v=*ap++;putnum(v,16,width,pad,*p=='X');}
     else if(*p=='%')putc_('%');
     else if(*p)putc_(*p);
     if(*p)p++;
    }
  }
}
int getkey(void){regs_init();R.ax=0;int16(&R);return R.ax;}
int key_ready(void){regs_init();R.ax=0x0100;int16(&R);return !(R.flags&0x40);}
static char tail_buf[128];
char *cmdtail(void){
  int n=peekb(my_ds(),0x80);int i;
  if(n>126)n=126;
  for(i=0;i<n;i++)tail_buf[i]=(char)peekb(my_ds(),0x81+i);
  tail_buf[n]=0;
  while(n>0&&(tail_buf[n-1]==13||tail_buf[n-1]==' '))tail_buf[--n]=0;
  {char*p=tail_buf;while(*p==' ')p++;return p;}
}
int parse_args(char*buf,char**argv,int max){
  int argc=0;char*p=buf;
  while(*p&&argc<max){
    while(*p==' '||*p=='\t')p++;
    if(!*p)break;
    if(*p=='"'){p++;argv[argc++]=p;while(*p&&*p!='"')p++;}
    else{argv[argc++]=p;while(*p&&*p!=' '&&*p!='\t')p++;}
    if(*p)*p++=0;
  }
  return argc;
}
int dos_open(const char*path,int mode){
  regs_init();R.ax=0x3d00|mode;R.dx=(u16)path;int21(&R);
  return (R.flags&1)?-1:(int)R.ax;
}
int dos_create(const char*path){
  regs_init();R.ax=0x3c00;R.cx=0x20;R.dx=(u16)path;int21(&R);
  return (R.flags&1)?-1:(int)R.ax;
}
int dos_close(int h){regs_init();R.ax=0x3e00;R.bx=h;int21(&R);return (R.flags&1)?-1:0;}
int dos_read(int h,void*buf,int n){
  regs_init();R.ax=0x3f00;R.bx=h;R.cx=n;R.dx=(u16)buf;int21(&R);
  return (R.flags&1)?-1:(int)R.ax;
}
int dos_write(int h,const void*buf,int n){
  regs_init();R.ax=0x4000;R.bx=h;R.cx=n;R.dx=(u16)buf;int21(&R);
  return (R.flags&1)?-1:(int)R.ax;
}
long dos_seek(int h,long off,int whence){
  regs_init();R.ax=0x4200|whence;R.bx=h;R.cx=(u16)(off>>16);R.dx=(u16)off;int21(&R);
  if(R.flags&1)return -1;
  return ((long)R.dx<<16)|R.ax;
}
int dos_delete(const char*path){regs_init();R.ax=0x4100;R.dx=(u16)path;int21(&R);return (R.flags&1)?-1:0;}
int dos_mkdir(const char*path){regs_init();R.ax=0x3900;R.dx=(u16)path;int21(&R);return (R.flags&1)?-1:0;}
int dos_rmdir(const char*path){regs_init();R.ax=0x3a00;R.dx=(u16)path;int21(&R);return (R.flags&1)?-1:0;}
int dos_rename(const char*o,const char*n){
  regs_init();R.ax=0x5600;R.dx=(u16)o;R.di=(u16)n;int21(&R);return (R.flags&1)?-1:0;
}
int dos_chdir(const char*path){regs_init();R.ax=0x3b00;R.dx=(u16)path;int21(&R);return (R.flags&1)?-1:0;}
void dos_getcwd(int drv,char*buf){
  regs_init();R.ax=0x4700;R.dx=drv;R.si=(u16)buf;int21(&R);
}
int dos_getdrive(void){regs_init();R.ax=0x1900;int21(&R);return R.ax&0xff;}
void dos_setdrive(int d){regs_init();R.ax=0x0e00;R.dx=d;int21(&R);}
char dta[64];
void dos_set_dta(void*p){regs_init();R.ax=0x1a00;R.dx=(u16)p;int21(&R);}
int dos_findfirst(const char*path,int attr){
  dos_set_dta(dta);
  regs_init();R.ax=0x4e00;R.cx=attr;R.dx=(u16)path;int21(&R);
  return (R.flags&1)?-1:0;
}
int dos_findnext(void){
  dos_set_dta(dta);
  regs_init();R.ax=0x4f00;int21(&R);
  return (R.flags&1)?-1:0;
}
int dos_error(void){ /* last INT21 error code (AH=59h) */
  regs_init();R.ax=0x5900;R.bx=0;int21(&R);
  return R.ax&0xff;
}
int dos_exec(const char*path,const char*tail){
  static char tailbuf[130];
  static u16 pb[7];
  int l=slen(tail);int i;
  if(l>126)l=126;
  tailbuf[0]=(char)l;
  for(i=0;i<l;i++)tailbuf[1+i]=tail[i];
  tailbuf[1+l]=13;
  pb[0]=0; /* inherit environment */
  pb[1]=(u16)tailbuf;pb[2]=my_ds();
  pb[3]=0x5c;pb[4]=my_ds();pb[5]=0x6c;pb[6]=my_ds();
  regs_init();R.ax=0x4b00;R.dx=(u16)path;R.bx=(u16)pb;int21(&R);
  return (R.flags&1)?-(int)R.ax:0;
}
int dos_exitcode(void){regs_init();R.ax=0x4d00;int21(&R);return R.ax&0xff;}
u16 dos_alloc(u16 paras){
  regs_init();R.ax=0x4800;R.bx=paras;int21(&R);
  return (R.flags&1)?0:R.ax;
}
int dos_free(u16 seg){regs_init();R.ax=0x4900;R.es=seg;int21(&R);return (R.flags&1)?-1:0;}
int dos_resize(u16 seg,u16 paras){
  regs_init();R.ax=0x4a00;R.es=seg;R.bx=paras;int21(&R);
  return (R.flags&1)?-1:0;
}
void shrink_self(u16 paras){dos_resize(my_ds(),paras);}
int dos_diskfree(int drv,u32*total,u32*freeb){
  regs_init();R.ax=0x3600|drv;int21(&R);
  if(R.ax==0xffff)return -1;
  *total=(u32)R.dx*R.ax*512;
  *freeb=(u32)R.bx*R.ax*512;
  return 0;
}
void dos_datetime(int*y,int*mo,int*d,int*h,int*mi,int*s){
  regs_init();R.ax=0x2a00;int21(&R);
  *y=R.cx;*mo=R.dx>>8;*d=R.dx&0xff;
  regs_init();R.ax=0x2c00;int21(&R);
  *h=R.cx>>8;*mi=R.cx&0xff;*s=R.dx>>8;
}
void dos_setdate(int y,int mo,int d){
  regs_init();R.ax=0x2b00;R.cx=y;R.dx=(mo<<8)|d;int21(&R);
}
void dos_settime(int h,int mi,int s){
  regs_init();R.ax=0x2d00;R.cx=(h<<8)|mi;R.dx=s<<8;int21(&R);
}
int file_exists(const char*path){
  return dos_findfirst(path,0x37)==0;
}
long file_size(const char*path){
  if(dos_findfirst(path,0x37))return -1;
  return *(long*)(dta+26);
}
int copy_file(const char*src,const char*dst){
  static char buf[4096];
  int hs=dos_open(src,0);int hd,n;
  if(hs<0)return -1;
  hd=dos_create(dst);
  if(hd<0){dos_close(hs);return -1;}
  while((n=dos_read(hs,buf,sizeof(buf)))>0){
    if(dos_write(hd,buf,n)<n){dos_close(hs);dos_close(hd);return -1;}
  }
  dos_close(hs);dos_close(hd);
  return 0;
}
void text_mode(void){regs_init();R.ax=0x0003;int10(&R);}
void cls_(void){
  regs_init();R.ax=0x0600;R.bx=0x0700;R.cx=0;R.dx=0x184f;int10(&R);
  gotoxy(0,0);
}
void gotoxy(int x,int y){
  regs_init();R.ax=0x0200;R.bx=0;R.dx=(y<<8)|x;int10(&R);
}
void cursor_off(void){regs_init();R.ax=0x0100;R.cx=0x2000;int10(&R);}
void cursor_on(void){regs_init();R.ax=0x0100;R.cx=0x0607;int10(&R);}
