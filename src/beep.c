/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Steve O'Doherty - Retro Systems Ireland */
/* BEEP: PC speaker test. Plays the AMDesk startup chime
   (original C-E-G-C arpeggio with echo tail), then click and
   error sounds. Restores the speaker gate bits afterwards.
   Standalone (no lib) so it fits on Setup Disk 2. */
typedef unsigned char u8;
typedef unsigned short u16;
#pragma aux inp_aux = "in al,dx" "xor ah,ah" parm [dx] value [ax];
static int inp_aux(int port);
#pragma aux outp_aux = "out dx,al" parm [dx] [ax];
static void outp_aux(int port,int v);
#pragma aux putc_aux = "mov ah,2" "int 21h" parm [dx] modify [ax];
static void putc_aux(int c);
static void puts_(const char*s){while(*s)putc_aux((u8)*s++);}
static void tone(u16 freq,int ticks){
  long end=*(long __far*)0x0040006cUL+ticks;
  if(freq){
    u16 div=(u16)(1193182UL/freq);
    outp_aux(0x43,0xb6);
    outp_aux(0x42,div&0xff);outp_aux(0x42,div>>8);
    outp_aux(0x61,inp_aux(0x61)|3);
  } else outp_aux(0x61,inp_aux(0x61)&0xfc);
  while(*(long __far*)0x0040006cUL<end){}
}
int main(void){
  static const u16 f[8]={523,659,784,1047,0,1053,790,1047};
  static const u8 t[8]={3,3,3,4,1,2,2,4};
  u8 saved=(u8)inp_aux(0x61);int i;
  puts_("AMDesk speaker test: startup chime...\r\n");
  for(i=0;i<8;i++)tone(f[i],t[i]);
  puts_("Click...\r\n");tone(1800,1);tone(0,3);
  puts_("Error...\r\n");tone(220,3);tone(185,3);
  outp_aux(0x61,(inp_aux(0x61)&0xfc)|(saved&3));
  puts_("Done. If you heard nothing, check the speaker.\r\n");
  return 0;
}
