/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Steve O'Doherty - Retro Systems Ireland */
/* Shared AMDesk graphics core: Hercules/EGA/CGA backends,
   themes, PC-speaker sound, Amstrad/serial/INT33 mouse and
   save-under cursor. Included by desktop.c and setup.c so
   the graphical installer draws with the exact primitives
   proven on the desktop. Drawing convention: c=1 ink,
   c=0 paper; col_ink/col_paper carry EGA colours. */
void amstrad_mouse_install(void);
void amstrad_mouse_remove(void);
extern u8 am_btn_state;
static int SW=640,SH=350;
static int gfx_herc=0;      /* backend: 0 EGA, 1 Hercules, 2 CGA */
static int gfx_force=0;     /* 0 auto, 1 Hercules, 2 EGA, 3 CGA */
static int gfx_detected=0;
#define MENUBAR_H 20
/* Icon grid cell: 80px wide so an 8-char basename (64px at 8px/char)
   keeps clear air either side; label wraps basename / .EXT on two
   lines under the glyph, GEM-style, instead of running into the
   neighbouring icon. */
#define ICON_CELL_W 80
#define ICON_CELL_H 68
static u8 font[96*14]; /* printable ASCII only: segment space */
static int font_h=14;
static int pattern_id=2;
/* Colour themes. Drawing stays 1-bit (c=1 ink, c=0 paper);
   col_ink/col_paper give the current section its EGA colours,
   set by each draw routine. Hercules ignores them (mono
   unchanged); CGA uses the theme foreground colour two-tone. */
struct Theme{const char*ini;const char*name;
  u8 desk,desk2,desk_txt,win,work,title,title_txt,hilite,hilite_txt,
     menu_bg,text,cga_fg;};
static const struct Theme themes[5]={
 {"TEAL","Teal",   3,11,15, 7,15, 1,15, 1,15, 7,0, 11},
 {"BLUE","Blue",   1, 9,15, 7,15, 3,15, 3,15, 7,0,  9},
 {"PUNCH","Punch", 0, 5,11, 0, 0, 5,15,11, 0, 0,11,13},
 {"GREEN","Green", 0, 0,10, 0, 0, 2, 0,10, 0, 0,10,10},
 {"AMBER","Amber", 0, 0,14, 0, 0, 6, 0,14, 0, 0,14,14}
};
static int theme_id=0; /* THEME= in AMDESK.INI, default Classic Teal */
static int col_ink=0,col_paper=15;
static void set_col(int ink,int paper){col_ink=ink;col_paper=paper;}
#define TH (themes[theme_id])
/* PC speaker sound via PIT channel 2 + port 61h. Non-blocking:
   a small note queue advanced by sound_poll() from the main,
   splash and dialog loops; durations in BIOS ticks (18.2Hz).
   Speaker gate bits are restored when the queue empties. */
static int sound_on=1; /* SOUND=ON/OFF in AMDESK.INI */
static u16 snd_freq[16];static u16 snd_ms[16]; /* durations in ms */
static int snd_head=0,snd_tail=0,snd_active=0;
static long snd_end=0;static u8 spk_saved=0xff;
static long snd_tick(void){return *(long __far*)0x0040006cUL;}
/* Millisecond clock from BIOS tick + PIT channel-0 counter
   (one BIOS tick is 55ms - far too coarse for a subtle
   click; Steve reported the 1-tick click lasted too long). */
static long snd_now_ms(void){
  u16 cnt;long t;
  outp_(0x43,0x00); /* latch channel 0 */
  cnt=inp_(0x40);cnt|=(u16)inp_(0x40)<<8;
  t=snd_tick();
  return t*55L+(65536L-cnt)/1193L;
}
static void tone_stop(void){
  if(spk_saved!=0xff)outp_(0x61,(inp_(0x61)&0xfc)|(spk_saved&3));
  snd_active=0;
}
static void tone_start(u16 freq){
  u16 div;
  if(spk_saved==0xff)spk_saved=inp_(0x61);
  if(!freq){outp_(0x61,inp_(0x61)&0xfc);return;}
  div=(u16)(1193182UL/freq);
  outp_(0x43,0xb6);
  outp_(0x42,div&0xff);outp_(0x42,div>>8);
  outp_(0x61,inp_(0x61)|3);
}
static void sound_poll(void){
  if(!snd_active)return;
  if(snd_now_ms()<snd_end)return;
  if(snd_head==snd_tail){tone_stop();return;}
  tone_start(snd_freq[snd_head]);
  snd_end=snd_now_ms()+snd_ms[snd_head];
  snd_head=(snd_head+1)&15;
}
/* Replaces any queued sound: clicks never stack or lag input. */
static void sound_play_ms(const u16*freqs,const u16*ms,int n){
  int i;
  if(!sound_on)return;
  snd_head=0;snd_tail=0;
  for(i=0;i<n&&i<15;i++){
    snd_freq[snd_tail]=freqs[i];snd_ms[snd_tail]=ms[i];
    snd_tail=(snd_tail+1)&15;
  }
  snd_active=1;snd_end=0;sound_poll();
}
static void snd_click(void){
  static const u16 f[1]={800};static const u16 t[1]={20};
  sound_play_ms(f,t,1);
}
static void snd_menu(void){
  static const u16 f[1]={700};static const u16 t[1]={25};
  sound_play_ms(f,t,1);
}
static void snd_error(void){
  static const u16 f[2]={220,185};static const u16 t[2]={60,60};
  sound_play_ms(f,t,2);
}
static void snd_calc(void){
  static const u16 f[1]={900};static const u16 t[1]={15};
  sound_play_ms(f,t,1);
}
/* Original startup chime: rising C-E-G-C major arpeggio in
   retro synth style, with a shorter detuned echo tail
   (PC speaker has no volume, so echo = shorter notes). */
static void snd_chime(void){
  static const u16 f[8]={523,659,784,1047,0,1053,790,1047};
  static const u16 t[8]={165,165,165,220,55,110,110,220};
  sound_play_ms(f,t,8); /* ~1.2s, unchanged */
}
static int mouse_speed=2;
static int view_mode=0; /* 0 icons 1 text */
static int boot_default_dos=0; /* BOOT=DESK/DOS in AMDESK.INI */
static int boot_time=30;       /* BOOTTIME= seconds, 0 = no wait */
static int sort_mode=0; /* 0 name 1 size 2 date 3 type */
static const u8 patterns[8][8]={
 {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
 {0x88,0x00,0x22,0x00,0x88,0x00,0x22,0x00},
 {0x55,0xaa,0x55,0xaa,0x55,0xaa,0x55,0xaa},
 {0xaa,0x55,0xaa,0x55,0xaa,0x55,0xaa,0x55},
 {0xff,0x88,0x88,0xff,0x88,0x88,0xff,0x88},
 {0x81,0x42,0x24,0x18,0x18,0x24,0x42,0x81},
 {0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff},
 {0x18,0x3c,0x7e,0xff,0xff,0x7e,0x3c,0x18}
};
/* ---------- graphics ---------- */
/* Clip rectangle honoured by every primitive: partial redraws
   repaint only the damaged region. paint_bytes instruments
   byte writes so redraw cost can be reasoned about on 8086. */
static int clip_x0=0,clip_y0=0,clip_x1=720,clip_y1=348;
/* rep stosb fill: one instruction loop in hardware instead of
   a C far-pointer loop per byte (the 8086 sweep killer). */
#pragma aux fill_bytes_aux = "push es" "mov es,ax" "mov di,bx" \
  "mov al,cl" "mov cx,dx" "cld" "rep stosb" "pop es" \
  parm [ax] [bx] [cx] [dx] modify [di];
static void fill_bytes_aux(u16 seg,u16 off,u8 val,u16 n);
static u16 gfx_seg=0xb000;
/* Row-address quarter table: row_off used to multiply and
   interleave per row per primitive. 88 entries cover every
   backend (Hercules banks / CGA banks / EGA linear) with a
   shift+add for the bank, no multiply anywhere. */
static u16 row_q[88];
static u8 __far*gfx_ptr=0;
static long paint_bytes=0;
static int defer_redraw=0;
static int font_bh=2;
#include "font8.h"
static void load_font(void){
  struct Regs r;int ch,row,stride;
  if(font_bh==3){
    font_h=8;
    for(ch=0;ch<96;ch++){
      for(row=0;row<14;row++)
        font[ch*14+row]=(ch<95&&row<8)?font8[ch][row]:0;
    }
    return;
  }
  /* BIOS 8x14 font (BH=2). Copy per-glyph honouring the BIOS
     stride CX, which is 16 on some mono BIOSes: copying a flat
     256*14 block would misalign every glyph after the first. */
  memset(&r,0,sizeof(r)); r.ax=0x1130; r.bx=font_bh<<8; r.ds=my_ds(); r.es=my_ds();
  int10(&r);
  stride=r.cx?r.cx:14;
  font_h=stride>14?14:stride;
  for(ch=0;ch<96;ch++){
    far_memcpy(my_ds(),(u16)(font+ch*14),r.es,
               (u16)(r.bp+(ch+32)*stride),font_h);
    for(row=font_h;row<14;row++)font[ch*14+row]=0;
  }
}
/* Hercules (and Paradise PEGA1A in MDTEXT mode): no BIOS graphics
   mode exists. Allow graphics via 3BFh, program the 6845 at
   3B4/3B5 for 720x348, mode control 3B8h = graphics+video,
   page 0 at B000h, scanlines interleaved in 4 banks 2000h apart,
   90 bytes per line. Register values are the standard Hercules
   table (RBIL port 03B4h / Hercules primer). */
static const u8 herc_gfx_regs[14]=
  {0x35,0x2d,0x2e,0x07,0x5b,0x02,0x57,0x57,0x02,0x03,0x00,0x00,0x00,0x00};
static const u8 herc_txt_regs[14]=
  {0x61,0x50,0x52,0x0f,0x19,0x06,0x19,0x19,0x02,0x0d,0x0b,0x0c,0x00,0x00};
static void herc_program(const u8*regs){
  int i;
  for(i=0;i<14;i++){outp_(0x3b4,i);outp_(0x3b5,regs[i]);}
  outp_(0x3b4,14);outp_(0x3b5,0);
  outp_(0x3b4,15);outp_(0x3b5,0);
}
static void herc_init(void){
  outp_(0x3bf,0x03);          /* allow graphics + page bit */
  outp_(0x3b8,0x00);          /* video off while reprogramming */
  herc_program(herc_gfx_regs);
  far_memset(0xb000,0,0,0x8000);
  outp_(0x3b8,0x0a);          /* graphics, video on, page 0 */
  SW=720;SH=348;
}
static void herc_text(void){
  int i;
  outp_(0x3b8,0x00);
  herc_program(herc_txt_regs);
  for(i=0;i<2000;i++)pokew(0xb000,i*2,0x0720);
  outp_(0x3b8,0x28);          /* text, video on, blink enabled */
  outp_(0x3bf,0x00);          /* graphics disallowed again */
}
static int bios_mode(void){
  struct Regs r;memset(&r,0,sizeof(r));r.ax=0x0f00;
  r.ds=my_ds();r.es=my_ds();int10(&r);return r.ax&0xff;
}
static void ega_init(void){
  struct Regs r;
  memset(&r,0,sizeof(r)); r.ax=0x0010; r.ds=my_ds(); r.es=my_ds(); int10(&r);
  SW=640;SH=350;
  /* EGA colour 640x350 (PC-ECD). Drawing uses Set/Reset +
     Enable Set/Reset + Bit Mask: one CPU byte write paints
     all four planes in the chosen colour, so colour costs
     the same byte-wide writes as mono did. Map mask 0Fh. */
  outp_(0x3c4,2); outp_(0x3c5,0x0f);
  outp_(0x3ce,0); outp_(0x3cf,0);
  outp_(0x3ce,1); outp_(0x3cf,0);      /* set/reset disabled */
  outp_(0x3ce,3); outp_(0x3cf,0);      /* function: replace */
  outp_(0x3ce,4); outp_(0x3cf,0);      /* read plane 0 */
  outp_(0x3ce,5); outp_(0x3cf,2);      /* write mode 2: byte=colour */
  outp_(0x3ce,8); outp_(0x3cf,0xff);   /* bit mask */
  /* Attribute controller: standard 16-colour palette
     (index = IRGB), overscan = desktop colour. Do not rely
     on the BIOS palette surviving mode set on the PEGA1A.
     Reading input status resets the address flip-flop. */
  {int i; inp_(0x3da);
   {static const u8 pal[16]={0,1,2,3,4,5,20,7,56,57,58,59,60,61,62,63};
    for(i=0;i<16;i++){outp_(0x3c0,i|0x20);outp_(0x3c0,pal[i]);}}
   outp_(0x3c0,0x31); outp_(0x3c0,TH.desk);
   outp_(0x3c0,0x32); outp_(0x3c0,0x0f);
   outp_(0x3c0,0x20);}
  load_font();
}
static void cga_init(void){
  struct Regs r;
  font_bh=3;load_font();font_bh=2;
  memset(&r,0,sizeof(r));r.ax=0x0006;r.ds=my_ds();r.es=my_ds();int10(&r);
  /* background black, foreground white */
  memset(&r,0,sizeof(r));r.ax=0x0b00;r.bx=0x0000;
  r.ds=my_ds();r.es=my_ds();int10(&r);
  memset(&r,0,sizeof(r));r.ax=0x0b00;r.bx=0x0100|TH.cga_fg;
  r.ds=my_ds();r.es=my_ds();int10(&r);
  outp_(0x3d9,TH.cga_fg); /* CGA colour-select: fg colour, mode 6 */
  SW=640;SH=200;
}
static void gfx_init_inner(void){
  if(gfx_detected){
    if(gfx_herc==1){font_bh=3;load_font();font_bh=2;herc_init();}
    else if(gfx_herc==2)cga_init();
    else ega_init();
    return;
  }
  gfx_detected=1;
  if(gfx_force==1){gfx_herc=1;font_bh=3;load_font();font_bh=2;herc_init();return;}
  if(gfx_force==2){gfx_herc=0;ega_init();return;}
  if(gfx_force==3){gfx_herc=2;cga_init();return;}
  /* Auto: BIOS mode 7 or equipment video bits 3 = mono text
     adapter (PC-MD/MDTEXT). EGA modes cannot display there,
     so go straight to Hercules without trying mode 0Fh. */
  if(bios_mode()==7||((peekw(0x40,0x10)>>4)&3)==3){
    gfx_herc=1;font_bh=3;load_font();font_bh=2;herc_init();return;
  }
  ega_init();
  if(bios_mode()!=0x10){      /* no EGA: try CGA mode 6 */
    gfx_herc=2;cga_init();
    if(bios_mode()!=0x06){    /* no CGA either: Hercules */
      gfx_herc=1;font_bh=3;load_font();font_bh=2;herc_init();
    }
  }
}
static void gfx_init(void){
  int y;
  gfx_init_inner();
  clip_x0=0;clip_y0=0;clip_x1=SW;clip_y1=SH;
  gfx_ptr=(u8 __far*)(gfx_herc==1?0xb0000000UL:
                      gfx_herc==2?0xb8000000UL:0xa0000000UL);
  gfx_seg=(u16)((u32)gfx_ptr>>16);
  for(y=0;y<88;y++)
    row_q[y]=(u16)(gfx_herc==1?y*90:gfx_herc==2?y*160:y*320);
}
static void gfx_text(void){
  if(gfx_herc==1)herc_text();
  text_mode();                /* mode 3; MDTEXT BIOS maps to 7 */
}
static void wait_vsync(void){
  int i;
  if(gfx_herc==1){
    /* 3BAh bit 7: vertical sync, inverted vs CGA (0 = retrace).
       Bounded either way so a clone with opposite polarity or
       no status bit can never hang the desktop. */
    for(i=0;i<20000;i++) if(inp_(0x3ba)&0x80) break;
    for(i=0;i<20000;i++) if(!(inp_(0x3ba)&0x80)) break;
    return;
  }
  for(i=0;i<20000;i++) if(!(inp_(0x3da)&8)) break;
  for(i=0;i<20000;i++) if(inp_(0x3da)&8) break;
}
static u16 row_off(int y){
  if(gfx_herc==1)return (u16)(((y&3)<<13)+row_q[y>>2]);
  if(gfx_herc==2)return (u16)(((y&1)<<13)+row_q[y>>2]+((y&2)?80:0));
  return (u16)(row_q[y>>2]+((y&3)*80));
}
#define ROW_OFF(y) row_off(y)
static u8 __far*gfx_base(void){return gfx_ptr;}
/* EGA colour write: set/reset colour + bit mask, latch loaded
   by a dummy read so masked-out bits keep their old colour. */
static int ega_cur=0;
static volatile u8 latch_sink; /* dummy reads must not optimise away */
static void ega_colour(int col){ega_cur=col;}
static void ega_put(u16 off,u8 mask){
  outp_(0x3ce,8);outp_(0x3cf,mask);
  latch_sink=gfx_ptr[off];  /* load latch for masked bits */
  gfx_ptr[off]=(u8)ega_cur; /* write mode 2: low 4 bits colour */
}
static void px(int x,int y,int c){
  u8 mask;
  if(x<clip_x0||x>=clip_x1||y<clip_y0||y>=clip_y1)return;
  mask=0x80>>(x&7);
  if(gfx_herc==0){ega_colour(c?col_ink:col_paper);
    ega_put(row_off(y)+(x>>3),mask);}
  else if(c)gfx_ptr[row_off(y)+(x>>3)]&=~mask;
  else gfx_ptr[row_off(y)+(x>>3)]|=mask;
  paint_bytes++;
}
static int getpx(int x,int y){
  if(x<0||x>=SW||y<0||y>=SH)return 0;
  return (gfx_ptr[row_off(y)+(x>>3)]&(0x80>>(x&7)))?0:1;
}
/* Byte-wide horizontal line: edge masks + whole-byte stores. */
static void hline(int x,int y,int w,int c){
  int x1,b,b0,b1;u8 m0,m1;u16 off;
  if(y<clip_y0||y>=clip_y1||w<=0)return;
  if(x<clip_x0){w-=clip_x0-x;x=clip_x0;}
  if(x+w>clip_x1)w=clip_x1-x;
  if(w<=0)return;
  x1=x+w-1;b0=x>>3;b1=x1>>3;
  m0=0xff>>(x&7);m1=0xff<<(7-(x1&7));
  off=row_off(y);
  if(gfx_herc==0){
    ega_colour(c?col_ink:col_paper);
    if(b0==b1)ega_put(off+b0,m0&m1);
    else{ega_put(off+b0,m0);
      outp_(0x3ce,8);outp_(0x3cf,0xff);
      for(b=b0+1;b<b1;b++)gfx_ptr[off+b]=(u8)ega_cur;
      ega_put(off+b1,m1);}
    paint_bytes+=(b1-b0+1);return;
  }
  if(b0==b1){
    u8 m=m0&m1;
    if(c)gfx_ptr[off+b0]&=~m;else gfx_ptr[off+b0]|=m;
    paint_bytes++;return;
  }
  if(c){gfx_ptr[off+b0]&=~m0;gfx_ptr[off+b1]&=~m1;}
  else{gfx_ptr[off+b0]|=m0;gfx_ptr[off+b1]|=m1;}
  if(b1-b0>1)fill_bytes_aux(gfx_seg,off+b0+1,c?0x00:0xff,b1-b0-1);
  paint_bytes+=(b1-b0+1);
}
static void vline(int x,int y,int h,int c){
  u8 mask;int yy,b;
  if(x<clip_x0||x>=clip_x1||h<=0)return;
  if(y<clip_y0){h-=clip_y0-y;y=clip_y0;}
  if(y+h>clip_y1)h=clip_y1-y;
  if(h<=0)return;
  mask=0x80>>(x&7);b=x>>3;
  if(gfx_herc==0){
    ega_colour(c?col_ink:col_paper);
    outp_(0x3ce,8);outp_(0x3cf,mask);
    for(yy=y;yy<y+h;yy++){
      latch_sink=gfx_ptr[row_off(yy)+b];gfx_ptr[row_off(yy)+b]=(u8)ega_cur;
    }
    paint_bytes+=h;return;
  }
  for(yy=y;yy<y+h;yy++){
    if(c)gfx_ptr[row_off(yy)+b]&=~mask;
    else gfx_ptr[row_off(yy)+b]|=mask;
  }
  paint_bytes+=h;
}
static void rect(int x,int y,int w,int h,int c){
  hline(x,y,w,c);hline(x,y+h-1,w,c);
  vline(x,y,h,c);vline(x+w-1,y,h,c);
}
static void fill_rect(int x,int y,int w,int h,int c){
  int yy,x1,b,b0,b1;u8 m0,m1,val=c?0x00:0xff;
  if(x<clip_x0){w-=clip_x0-x;x=clip_x0;}
  if(y<clip_y0){h-=clip_y0-y;y=clip_y0;}
  if(x+w>clip_x1)w=clip_x1-x;
  if(y+h>clip_y1)h=clip_y1-y;
  if(w<=0||h<=0)return;
  x1=x+w-1;b0=x>>3;b1=x1>>3;
  m0=0xff>>(x&7);m1=0xff<<(7-(x1&7));
  if(gfx_herc==0){
    ega_colour(c?col_ink:col_paper);
    for(yy=y;yy<y+h;yy++){
      u16 off=row_off(yy);
      if(b0==b1)ega_put(off+b0,m0&m1);
      else{ega_put(off+b0,m0);
        outp_(0x3ce,8);outp_(0x3cf,0xff);
        if(b1-b0>1)fill_bytes_aux(gfx_seg,off+b0+1,(u8)ega_cur,b1-b0-1);
        ega_put(off+b1,m1);}
    }
    paint_bytes+=(long)h*(b1-b0+1);return;
  }
  for(yy=y;yy<y+h;yy++){
    u16 off=row_off(yy);
    if(b0==b1){
      u8 m=m0&m1;
      gfx_ptr[off+b0]=(gfx_ptr[off+b0]&~m)|(val&m);
    }else{
      gfx_ptr[off+b0]=(gfx_ptr[off+b0]&~m0)|(val&m0);
      if(b1-b0>1)fill_bytes_aux(gfx_seg,off+b0+1,val,b1-b0-1);
      gfx_ptr[off+b1]=(gfx_ptr[off+b1]&~m1)|(val&m1);
    }
  }
  paint_bytes+=(long)h*(b1-b0+1);
}
/* Dither fill, byte-wide: screen bytes are byte-aligned so the
   pattern row byte maps directly (inverted: bit set = paper). */
static void pattern_rect(int x,int y,int w,int h,int pat){
  int yy,x1,b,b0,b1;u8 m0,m1;
  if(x<clip_x0){w-=clip_x0-x;x=clip_x0;}
  if(y<clip_y0){h-=clip_y0-y;y=clip_y0;}
  if(x+w>clip_x1)w=clip_x1-x;
  if(y+h>clip_y1)h=clip_y1-y;
  if(w<=0||h<=0)return;
  x1=x+w-1;b0=x>>3;b1=x1>>3;
  m0=0xff>>(x&7);m1=0xff<<(7-(x1&7));
  if(gfx_herc==0){
    for(yy=y;yy<y+h;yy++){
      u16 off=row_off(yy);
      u8 im=patterns[pat][yy&7];
      ega_colour(col_paper);
      if(b0==b1)ega_put(off+b0,m0&m1);
      else{ega_put(off+b0,m0);
        outp_(0x3ce,8);outp_(0x3cf,0xff);
        if(b1-b0>1)fill_bytes_aux(gfx_seg,off+b0+1,(u8)ega_cur,b1-b0-1);
        ega_put(off+b1,m1);}
      if(col_ink!=col_paper&&im){
        ega_colour(col_ink);
        for(b=b0;b<=b1;b++){
          u8 m=im;
          if(b==b0)m&=m0;
          if(b==b1)m&=m1;
          if(m)ega_put(off+b,m);
        }
      }
    }
    paint_bytes+=(long)h*(b1-b0+1);return;
  }
  for(yy=y;yy<y+h;yy++){
    u16 off=row_off(yy);
    u8 val=~patterns[pat][yy&7];
    if(b0==b1){
      u8 m=m0&m1;
      gfx_ptr[off+b0]=(gfx_ptr[off+b0]&~m)|(val&m);
    }else{
      gfx_ptr[off+b0]=(gfx_ptr[off+b0]&~m0)|(val&m0);
      if(b1-b0>1)fill_bytes_aux(gfx_seg,off+b0+1,val,b1-b0-1);
      gfx_ptr[off+b1]=(gfx_ptr[off+b1]&~m1)|(val&m1);
    }
  }
  paint_bytes+=(long)h*(b1-b0+1);
}
static void ega_xor_put(u16 off,u8 mask){
  outp_(0x3ce,8);outp_(0x3cf,mask);
  latch_sink=gfx_ptr[off];
  gfx_ptr[off]=0xff;
}
static void hline_xor(int x,int y,int w){
  int x1,b,b0,b1;u8 m0,m1;u16 off;
  if(y<clip_y0||y>=clip_y1||w<=0)return;
  if(x<clip_x0){w-=clip_x0-x;x=clip_x0;}
  if(x+w>clip_x1)w=clip_x1-x;
  if(w<=0)return;
  x1=x+w-1;b0=x>>3;b1=x1>>3;
  m0=0xff>>(x&7);m1=0xff<<(7-(x1&7));off=row_off(y);
  if(gfx_herc==0){
    /* XOR function with set/reset=15 complements every plane */
    outp_(0x3ce,5);outp_(0x3cf,0);
    outp_(0x3ce,3);outp_(0x3cf,0x18);
    if(b0==b1)ega_xor_put(off+b0,m0&m1);
    else{ega_xor_put(off+b0,m0);
      for(b=b0+1;b<b1;b++)ega_xor_put(off+b,0xff);
      ega_xor_put(off+b1,m1);}
    outp_(0x3ce,3);outp_(0x3cf,0);
    paint_bytes+=(b1-b0+1);return;
  }
  if(b0==b1){gfx_ptr[off+b0]^=(m0&m1);paint_bytes++;return;}
  gfx_ptr[off+b0]^=m0;
  for(b=b0+1;b<b1;b++)gfx_ptr[off+b]^=0xff;
  gfx_ptr[off+b1]^=m1;
  paint_bytes+=(b1-b0+1);
}
static void xor_rect(int x,int y,int w,int h){
  int yy;u8 mask;
  hline_xor(x,y,w);hline_xor(x,y+h-1,w);
  if(gfx_herc==0){
    outp_(0x3ce,5);outp_(0x3cf,0);
    outp_(0x3ce,3);outp_(0x3cf,0x18);
    if(x>=clip_x0&&x<clip_x1){
      mask=0x80>>(x&7);
      for(yy=y+1;yy<y+h-1;yy++)
        if(yy>=clip_y0&&yy<clip_y1)ega_xor_put(row_off(yy)+(x>>3),mask);
    }
    if(x+w-1>=clip_x0&&x+w-1<clip_x1){
      mask=0x80>>((x+w-1)&7);
      for(yy=y+1;yy<y+h-1;yy++)
        if(yy>=clip_y0&&yy<clip_y1)
          ega_xor_put(row_off(yy)+((x+w-1)>>3),mask);
    }
    outp_(0x3ce,3);outp_(0x3cf,0);
    outp_(0x3ce,5);outp_(0x3cf,2);
    return;
  }
  if(x>=clip_x0&&x<clip_x1){
    mask=0x80>>(x&7);
    for(yy=y+1;yy<y+h-1;yy++)
      if(yy>=clip_y0&&yy<clip_y1)gfx_ptr[row_off(yy)+(x>>3)]^=mask;
  }
  if(x+w-1>=clip_x0&&x+w-1<clip_x1){
    mask=0x80>>((x+w-1)&7);
    for(yy=y+1;yy<y+h-1;yy++)
      if(yy>=clip_y0&&yy<clip_y1)
        gfx_ptr[row_off(yy)+((x+w-1)>>3)]^=mask;
  }
}
/* Glyph blit: one byte store per row when byte-aligned (the
   common case: text x positions are mostly multiples of 8
   offset by window x), two shifted stores otherwise. */
static void draw_char(int x,int y,char ch,int fg,int bg){
  int row;u8*fp=font+(((u8)ch>=32&&(u8)ch<128)?((u8)ch-32):0)*14;
  u8 fgm=fg?0xff:0x00,bgm=bg?0xff:0x00;
  if(x+8<=clip_x0||x>=clip_x1||y+font_h<=clip_y0||y>=clip_y1)return;
  if(x>=clip_x0&&x+8<=clip_x1&&y>=clip_y0&&y+font_h<=clip_y1){
    int b=x>>3,sh=x&7;
    if(gfx_herc==0){
      int bgc=bg?col_ink:col_paper,fgc=fg?col_ink:col_paper;
      for(row=0;row<font_h;row++){
        u8 bits=fp[row];
        u16 off=row_off(y+row)+b;
        ega_colour(bgc);
        if(sh==0)ega_put(off,0xff);
        else{ega_put(off,0xff>>sh);
             ega_put(off+1,(u8)(0xff<<(8-sh)));}
        if(fgc!=bgc&&bits){
          ega_colour(fgc);
          if(sh==0)ega_put(off,bits);
          else{ega_put(off,bits>>sh);
               ega_put(off+1,(u8)(bits<<(8-sh)));}
        }
      }
      paint_bytes+=font_h*(sh?2:1)*2;
      return;
    }
    for(row=0;row<font_h;row++){
      u8 bits=fp[row];
      u8 val=~((bits&fgm)|(~bits&bgm));
      u16 off=row_off(y+row)+b;
      if(sh==0)gfx_ptr[off]=val;
      else{
        u8 m=0xff>>sh;
        gfx_ptr[off]=(gfx_ptr[off]&~m)|((val>>sh)&m);
        gfx_ptr[off+1]=(gfx_ptr[off+1]&~(0xff<<(8-sh)))|
                       ((val<<(8-sh))&(0xff<<(8-sh)));
      }
    }
    paint_bytes+=font_h*(sh?2:1);
    return;
  }
  for(row=0;row<font_h;row++){
    int col;u8 bits=fp[row];
    for(col=0;col<8;col++)
      px(x+col,y+row,(bits&(0x80>>col))?fg:bg);
  }
}
static void draw_text(int x,int y,const char*s,int fg,int bg){
  while(*s){draw_char(x,y,*s++,fg,bg);x+=8;}
}
static int text_w(const char*s){return slen(s)*8;}
static void draw_text_center(int cx,int y,const char*s,int fg,int bg){
  draw_text(cx-text_w(s)/2,y,s,fg,bg);
}
/* Windows 3.0-spirit bevelled border (original drawing code):
   raised = white top/left inner edge, black bottom/right. */
static void bevel_rect(int x,int y,int w,int h,int raised){
  int si=col_ink,sp=col_paper;
  set_col(TH.text,theme_id==2?13:15);
  rect(x,y,w,h,1);
  hline(x+1,y+1,w-2,raised?0:1);
  vline(x+1,y+1,h-2,raised?0:1);
  hline(x+1,y+h-2,w-2,raised?1:0);
  vline(x+w-2,y+1,h-2,raised?1:0);
  set_col(si,sp);
}
static void draw_text_big(int cx,int y,const char*s,int scale){
  int x=cx-(int)slen(s)*8*scale/2;
  while(*s){
    u8*fp=font+(((u8)*s>=32&&(u8)*s<128)?((u8)*s-32):0)*14;int row,col;
    for(row=0;row<14;row++){
      col=0;
      while(col<8){
        if(fp[row]&(0x80>>col)){
          int run=1;
          while(col+run<8&&(fp[row]&(0x80>>(col+run))))run++;
          fill_rect(x+col*scale,y+row*scale,run*scale,scale,1);
          col+=run;
        }else col++;
      }
    }
    x+=8*scale;s++;
  }
}
/* Original AMDesk logo: a bevelled window with a bold A and
   title bar, drawn from primitives (no third-party artwork). */
static void draw_logo(int cx,int cy,int big){
  int w=big?150:96,h=big?104:68;
  int x=cx-w/2,y=cy-h/2;
  set_col(TH.title,TH.work);
  fill_rect(x,y,w,h,0);
  bevel_rect(x,y,w,h,1);
  fill_rect(x+3,y+3,w-6,big?16:12,1);
  draw_text_center(cx,y+(big?4:2),"AMDesk",0,1);
  /* bold A */
  {int ax=cx-(big?26:17),ay=y+(big?30:20),aw=big?52:34,ah=big?58:38;
   int i;
   for(i=0;i<ah;i++){
     int spread=i*aw/(2*ah);
     fill_rect(ax+aw/2-spread-(big?4:3),ay+i,big?8:6,1,1);
     fill_rect(ax+aw/2+spread-(big?4:3),ay+i,big?8:6,1,1);
   }
   fill_rect(ax+aw/4,ay+ah*3/5,aw/2,big?6:4,1);
  }
}
static void draw_wallpaper(void){
  int cy=SH/2+10;
  if(SH<300)cy=SH/2+16;
  draw_logo(SW/2,cy-(SH<300?34:52),SH>=300);
  set_col(TH.desk_txt,TH.desk);
  draw_text_center(SW/2,cy+(SH<300?8:14),"Built for Amstrad Systems",1,0);
}
/* ---------- mouse ---------- */
static int mx=320,my=175,mbtn=0,mbtn_prev=0;
static int mx_acc=0,my_acc=0;
static int mouse_kind=0; /* 0 none 1 amstrad 2 serial 3 int33 */
static int serial_state=0; static u8 serial_buf[3];
static void mouse_init(void){
  struct Regs r;
  /* Amstrad counters: read+clear */
  inp_(0x78); outp_(0x78,0); inp_(0x7a); outp_(0x7a,0);
  amstrad_mouse_install();
  mouse_kind=1;
  /* serial COM1 init for fallback detection */
  outp_(0x3f9,0); outp_(0x3fb,0x80); outp_(0x3f8,0x60); outp_(0x3f9,0);
  outp_(0x3fb,3); outp_(0x3fc,0x0b);
  /* INT33 check - only if a driver vector actually exists.
     Calling INT 33h with no mouse driver can jump through a
     null/dummy vector and hang on a blank graphics screen on
     real BIOSes (QEMU's dummy IRET hides this). */
  {u16 voff=peekw(0,0x33*4),vseg=peekw(0,0x33*4+2);
   if(voff||vseg){
     if(peekb(vseg,voff)!=0xcf){ /* not a bare IRET */
       memset(&r,0,sizeof(r)); r.ax=0; r.ds=my_ds(); r.es=my_ds();
       int33(&r);
       if(r.ax==0xffff)mouse_kind=3;
     }
   }}
}
static void mouse_poll(void){
  mbtn_prev=mbtn;
  if(mouse_kind==1){
    int dx,dy;
    dx=(s8)inp_(0x78); outp_(0x78,0);
    dy=(s8)inp_(0x7a); outp_(0x7a,0);
    /* Absent counters float to FFh: -1,-1 on every poll would
       drive the pointer into a corner. Real idle reads 0. */
    if(dx==-1&&dy==-1){dx=0;dy=0;}
    mx_acc+=dx*(mouse_speed+1);mx+=mx_acc/2;mx_acc%=2;
    my_acc-=dy*(mouse_speed+1);my+=my_acc/2;my_acc%=2;
    mbtn=am_btn_state&3;
  }
  if(mouse_kind==2||mouse_kind==1){
    /* serial fallback packets (also works if Amstrad absent) */
    {int guard=0; while((inp_(0x3fd)&1)&&guard++<64){
      u8 b=inp_(0x3f8);
      if(serial_state==0){
        if((b&0x40)){serial_buf[0]=b;serial_state=1;}
      } else {
        serial_buf[serial_state++]=b;
        if(serial_state>=3){
          int dx=(s8)(((serial_buf[0]&3)<<6)|(serial_buf[1]&0x3f));
          int dy=(s8)(((serial_buf[0]&0x0c)<<4)|(serial_buf[2]&0x3f));
          if(dx&0x80)dx-=256; if(dy&0x80)dy-=256;
          mx_acc+=dx*(mouse_speed+1);mx+=mx_acc/2;mx_acc%=2;
          my_acc+=dy*(mouse_speed+1);my+=my_acc/2;my_acc%=2;
          if(mouse_kind!=1)mbtn=((serial_buf[0]&0x20)?1:0)|((serial_buf[0]&0x10)?2:0);
          else if(serial_buf[0]&0x30){mouse_kind=2;
            mbtn=((serial_buf[0]&0x20)?1:0)|((serial_buf[0]&0x10)?2:0);}
          serial_state=0;
        }
      }
    }}
  }
  if(mouse_kind==3){
    struct Regs r; memset(&r,0,sizeof(r)); r.ax=3; r.ds=my_ds(); r.es=my_ds();
    int33(&r);
    mx=r.cx; my=r.dx; mbtn=r.bx&3;
  }
  if(mx<0)mx=0; if(mx>=SW)mx=SW-1;
  if(my<0)my=0; if(my>=SH)my=SH-1;
}
static const u8 cursor_bits[16][2]={
 {0x80,0},{0xc0,0},{0xe0,0},{0xf0,0},{0xf8,0},{0xfc,0},{0xfe,0},{0xff,0},
 {0xff,0x80},{0xfc,0},{0xec,0},{0xc6,0},{0x86,0},{0x03,0},{0x03,0},{0,0}
};
static const u8 hourglass_bits[16][2]={
 {0x7e,0},{0x42,0},{0x42,0},{0x24,0},{0x18,0},{0x18,0},{0x24,0},{0x42,0},
 {0x42,0},{0x7e,0},{0,0},{0,0},{0,0},{0,0},{0,0},{0,0}
};
static int cursor_shown=0,cursor_x=0,cursor_y=0;
static int cursor_hourglass=0;
/* Save-under cursor: white-filled arrow with black outline,
   visible on white windows and dither alike. Movement touches
   at most 16 rows x 3 bytes; it never repaints the scene.
   show/hide are idempotent (the old XOR cursor erased itself
   whenever show was called twice, e.g. after every redraw). */
static u8 cursor_save[16][3][4];
static int cursor_save_bx=0,cursor_save_by=0;
static int cursor_save_nb=0,cursor_save_rows=0;
static void cursor_draw(void){
  const u8 (*bits)[2]=cursor_hourglass?hourglass_bits:cursor_bits;
  int row,b;
  cursor_save_bx=cursor_x>>3;
  cursor_save_by=cursor_y;
  cursor_save_nb=((cursor_x&7)+14+7)>>3;
  if(cursor_save_bx+cursor_save_nb>SW/8)
    cursor_save_nb=SW/8-cursor_save_bx;
  cursor_save_rows=16;
  if(cursor_save_by+cursor_save_rows>SH)
    cursor_save_rows=SH-cursor_save_by;
  if(cursor_save_by<0){cursor_save_rows+=cursor_save_by;cursor_save_by=0;}
  if(gfx_herc==0){
    int pl;
    for(pl=0;pl<4;pl++){
      outp_(0x3ce,4);outp_(0x3cf,pl);
      for(row=0;row<cursor_save_rows;row++)
        for(b=0;b<cursor_save_nb;b++)
          cursor_save[row][b][pl]=gfx_ptr[row_off(cursor_save_by+row)+
                                       cursor_save_bx+b];
    }
    outp_(0x3ce,4);outp_(0x3cf,0);
  } else
  for(row=0;row<cursor_save_rows;row++)
    for(b=0;b<cursor_save_nb;b++)
      cursor_save[row][b][0]=gfx_ptr[row_off(cursor_save_by+row)+
                                   cursor_save_bx+b];
  for(row=0;row<16;row++){
    int yy=cursor_y+row;
    u16 fill,outline,dil;
    if(yy<0||yy>=SH)continue;
    fill=(((u16)bits[row][0]<<8)|bits[row][1])>>1;
    dil=fill|(fill<<1)|(fill>>1);
    if(row>0)dil|=(((u16)bits[row-1][0]<<8)|bits[row-1][1])>>1;
    if(row<15)dil|=(((u16)bits[row+1][0]<<8)|bits[row+1][1])>>1;
    outline=dil&~fill;
    /* 16-bit mask aligned so bit15 = cursor_x; shift into
       screen bytes starting at cursor_save_bx */
    {int sh=cursor_x&7;
     u32 fmask=(u32)fill<<(16-sh);
     u32 omask=(u32)outline<<(16-sh);
     u16 off=row_off(yy)+cursor_save_bx;
     for(b=0;b<cursor_save_nb;b++){
       u8 fm=(u8)(fmask>>(24-b*8));
       u8 om=(u8)(omask>>(24-b*8));
       if(gfx_herc==0){
         /* white fill, black outline: visible on every theme */
         if(fm){ega_colour(15);ega_put(off+b,fm);}
         if(om){ega_colour(0);ega_put(off+b,om);}
       } else
       /* fill = paper (bit set), outline = ink (bit clear) */
       gfx_ptr[off+b]=(gfx_ptr[off+b]&~(fm|om))|fm;
     }
     paint_bytes+=cursor_save_nb;
    }
  }
}
static void cursor_hide(void){
  int row,b;
  if(!cursor_shown)return;
  if(gfx_herc==0){
    int pl;
    outp_(0x3ce,5);outp_(0x3cf,0);       /* write mode 0 */
    outp_(0x3ce,8);outp_(0x3cf,0xff);
    for(pl=0;pl<4;pl++){
      outp_(0x3c4,2);outp_(0x3c5,1<<pl);
      for(row=0;row<cursor_save_rows;row++)
        for(b=0;b<cursor_save_nb;b++)
          gfx_ptr[row_off(cursor_save_by+row)+cursor_save_bx+b]=
            cursor_save[row][b][pl];
    }
    outp_(0x3c4,2);outp_(0x3c5,0x0f);
    outp_(0x3ce,5);outp_(0x3cf,2);
  } else
  for(row=0;row<cursor_save_rows;row++)
    for(b=0;b<cursor_save_nb;b++)
      gfx_ptr[row_off(cursor_save_by+row)+cursor_save_bx+b]=
        cursor_save[row][b][0];
  paint_bytes+=(long)cursor_save_rows*cursor_save_nb;
  cursor_shown=0;
}
static void cursor_show(void){
  if(cursor_shown&&cursor_x==mx&&cursor_y==my)return;
  if(cursor_shown)cursor_hide();
  cursor_x=mx;cursor_y=my;cursor_draw();cursor_shown=1;
}
static void set_hourglass(int on){
  if(cursor_hourglass==on)return;
  cursor_hide();cursor_hourglass=on;cursor_show();
}
static void cursor_update(void){
  if(!cursor_shown||cursor_x!=mx||cursor_y!=my)cursor_show();
}
