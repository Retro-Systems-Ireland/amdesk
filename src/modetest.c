/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Steve O'Doherty - Retro Systems Ireland */
/* AMDesk OS MODETST: staged graphics diagnostic for the PC1640
   PC-MD / Paradise PEGA1A. Each stage prints a text checkpoint
   first, then sets a mode and draws; press a key between stages.
   Report the last stage/checkpoint you see and what the screen
   shows (border/blocks/text, blank, cursor only).
   Stages: report mode/equipment, mode 0Fh all planes, mode 0Fh
   plane-by-plane blocks, mode 10h, Hercules 720x348, back to
   text. MODETST /H runs only the Hercules stage. On a PC1640
   with PC-MD in MDTEXT DIP mode the EGA stages show cursor
   only (BIOS mode 7) and the Hercules stage is the one that
   should draw. */
#include "lib.h"
static u8 font[256*14];
#include "font8.h"
static int cur_mode(void){
  struct Regs r;memset(&r,0,sizeof(r));r.ax=0x0f00;
  r.ds=my_ds();r.es=my_ds();int10(&r);return r.ax&0xff;
}
static void set_mode(int m){
  struct Regs r;memset(&r,0,sizeof(r));r.ax=m;
  r.ds=my_ds();r.es=my_ds();int10(&r);
}
static void planes(int mask){
  outp_(0x3c4,2);outp_(0x3c5,mask);
  outp_(0x3ce,4);outp_(0x3cf,0);
  outp_(0x3ce,5);outp_(0x3cf,0);
  outp_(0x3ce,8);outp_(0x3cf,0xff);
}
static void palette(void){
  int i;inp_(0x3da);inp_(0x3ba);
  for(i=0;i<16;i++){outp_(0x3c0,i|0x20);outp_(0x3c0,i?0x3f:0x00);}
  outp_(0x3c0,0x31);outp_(0x3c0,0x00);
  outp_(0x3c0,0x32);outp_(0x3c0,0x0f);
  outp_(0x3c0,0x20);
}
static void px(int x,int y,int white){
  u8 __far*p=(u8 __far*)0xa0000000UL;
  u16 off=y*80+(x>>3);u8 m=0x80>>(x&7);
  if(white)p[off]|=m;else p[off]&=~m;
}
static void clear_gfx(void){
  u8 __far*p=(u8 __far*)0xa0000000UL;u16 o;
  planes(0x0f);
  for(o=0;o<80*350;o++)p[o]=0;
}
static void border_diag(void){
  int x,y,i;
  for(x=0;x<640;x++){px(x,0,1);px(x,1,1);px(x,348,1);px(x,349,1);}
  for(y=0;y<350;y++){px(0,y,1);px(1,y,1);px(638,y,1);px(639,y,1);}
  for(i=0;i<640;i++){px(i,i*350/640,1);px(i,349-i*350/640,1);}
}
static void block(int x0,int y0,int x1,int y1){
  int x,y;for(y=y0;y<y1;y++)for(x=x0;x<x1;x++)px(x,y,1);
}
static void gtext(int cx,int cy,const char*msg){
  while(*msg){
    u8*fp=font+(u8)*msg*14;int row,col;
    for(row=0;row<14;row++)for(col=0;col<8;col++)
      if(fp[row]&(0x80>>col))px(cx+col,cy+row,1);
    cx+=8;msg++;
  }
}
static void load_font(void){
  struct Regs r;memset(&r,0,sizeof(r));r.ax=0x1130;r.bx=0x0200;
  r.ds=my_ds();r.es=my_ds();int10(&r);
  printf_("Font call INT10 1130: ES=%04X BP=%04X CX=%d\n",r.es,r.bp,r.cx);
  {int ch,stride=r.cx?r.cx:14;
   for(ch=0;ch<256;ch++)
     far_memcpy(my_ds(),(u16)(font+ch*14),r.es,
                (u16)(r.bp+ch*stride),14);}
}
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
static void herc_px(int x,int y){
  u8 __far*p=(u8 __far*)0xb0000000UL;
  u16 off=(u16)(((y&3)<<13)+((y>>2)*90)+(x>>3));
  p[off]|=0x80>>(x&7);
}
static void herc_stage(void){
  int x,y,i;
  outp_(0x3bf,0x03);
  outp_(0x3b8,0x00);
  herc_program(herc_gfx_regs);
  far_memset(0xb000,0,0,0x8000);
  outp_(0x3b8,0x0a);
  for(x=0;x<720;x++){herc_px(x,0);herc_px(x,1);herc_px(x,346);herc_px(x,347);}
  for(y=0;y<348;y++){herc_px(0,y);herc_px(1,y);herc_px(718,y);herc_px(719,y);}
  for(i=0;i<720;i++){herc_px(i,i*348/720);herc_px(i,347-i*348/720);}
  for(y=40;y<120;y++)for(x=40;x<200;x++)herc_px(x,y);
  {const char*msg="MODETST stage4 Hercules 720x348";int cx=220;
   while(*msg){
     int row,col;
     for(row=0;row<8;row++)for(col=0;col<8;col++)
       if(*msg>=32&&*msg<127&&(font8[*msg-32][row]&(0x80>>col)))
         herc_px(cx+col,170+row);
     cx+=8;msg++;
   }}
  getkey();
  outp_(0x3b8,0x00);
  herc_program(herc_txt_regs);
  for(i=0;i<2000;i++)pokew(0xb000,i*2,0x0720);
  outp_(0x3b8,0x28);
  outp_(0x3bf,0x00);
  text_mode();cls_();
}
int main(void){
  int equip;
  shrink_self(0x1000);
  puts_("AMDesk 1.0 MODETST by Steve O'Doherty - Retro Systems Ireland (C) 2026\n");
  printf_("Stage 0: current BIOS mode = %02Xh\n",cur_mode());
  {char*tail=cmdtail();int i;
   for(i=0;tail[i];i++)if(tail[i]=='H'||tail[i]=='h'){
     load_font();
     puts_("Hercules stage only. Press a key...");
     getkey();
     herc_stage();
     puts_("Hercules stage done. Border/diagonals/block/text?");
     return 0;
   }}
  equip=peekw(0x40,0x10);
  printf_("Equipment word 40:10 = %04X, initial video bits = %d\n",
    equip,(equip>>4)&3);
  puts_("  (0=EGA/VGA BIOS, 1=40col colour, 2=80col colour,\n");
  puts_("   3=80col mono - check MD DIP switches if unexpected)\n");
  load_font();
  puts_("Press a key for Stage 1: mode 0Fh, all planes...");
  getkey();
  set_mode(0x0f);planes(0x0f);palette();clear_gfx();border_diag();
  block(40,40,200,120);
  gtext(200,170,"MODETST stage1 mode0F all-planes");
  getkey();
  text_mode();cls_();
  printf_("Stage 1 done. Mode now %02Xh. Did you see border,\n",cur_mode());
  puts_("diagonals, block and text? Press a key for Stage 2:\n");
  puts_("mode 0Fh plane-by-plane (4 blocks = planes 0,1,2,3)...");
  getkey();
  set_mode(0x0f);palette();clear_gfx();
  {int pl;for(pl=0;pl<4;pl++){
     planes(1<<pl);
     block(40+pl*150,100,140+pl*150,220);
   }}
  planes(0x0f);border_diag();
  gtext(160,260,"MODETST stage2 planes 0 1 2 3");
  getkey();
  text_mode();cls_();
  puts_("Stage 2 done. How many blocks did you see (0-4)?\n");
  puts_("Press a key for Stage 3: mode 10h (EGA 640x350)...\n");
  getkey();
  set_mode(0x10);planes(0x0f);palette();clear_gfx();border_diag();
  block(440,40,600,120);
  gtext(200,170,"MODETST stage3 mode10");
  getkey();
  text_mode();cls_();
  printf_("Stage 3 done. Mode now %02Xh.\n",cur_mode());
  puts_("Press a key for Stage 4: Hercules 720x348 (B000h)...\n");
  getkey();
  herc_stage();
  printf_("Stage 4 done. Mode now %02Xh.\n",cur_mode());
  puts_("Press a key for Stage 5: CGA mode 6 640x200...\n");
  getkey();
  set_mode(0x06);
  {int x,y,i;u8 __far*pp=(u8 __far*)0xb8000000UL;
   for(i=0;i<0x4000;i++)pp[i]=0;
   for(x=0;x<640;x++){
     pp[(x>>3)]|=0x80>>(x&7);pp[80+(x>>3)]|=0x80>>(x&7);
     pp[0x2000+99*80+(x>>3)]|=0x80>>(x&7);
     pp[99*80+(x>>3)]|=0x80>>(x&7);
   }
   for(y=0;y<200;y++){
     u16 o=(u16)(((y&1)<<13)+((y>>1)*80));
     pp[o]|=0xc0;pp[o+79]|=0x03;
   }
   for(y=20;y<80;y++)for(x=40;x<200;x++){
     u16 o=(u16)(((y&1)<<13)+((y>>1)*80)+(x>>3));
     pp[o]|=0x80>>(x&7);
   }
   {const char*msg="MODETST stage5 CGA mode6";int cx=220;
    while(*msg){
      u8*fp=font+(u8)*msg*14;int row,col;
      for(row=0;row<14;row++)for(col=0;col<8;col++)
        if(fp[row]&(0x80>>col)){
          int yy=100+row;
          u16 o=(u16)(((yy&1)<<13)+((yy>>1)*80)+((cx+col)>>3));
          pp[o]|=0x80>>((cx+col)&7);
        }
      cx+=8;msg++;
    }}
  }
  getkey();
  text_mode();cls_();
  printf_("Stage 5 done. Mode now %02Xh.\n",cur_mode());
  puts_("MODETST complete. Report each stage: seen / blank /\n");
  puts_("cursor only, and the Stage 0 mode/equipment values.\n");
  return 0;
}
