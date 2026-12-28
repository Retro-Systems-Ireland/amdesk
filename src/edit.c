/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Steve O'Doherty - Retro Systems Ireland */
/* AMDesk OS full-screen text editor. F2 save, Esc exit. */
#include "lib.h"
static char text[32768];
void memmove_(int dst,int src,int n){
  int i;
  if(dst>src){for(i=n-1;i>=0;i--)text[dst+i]=text[src+i];}
  else{for(i=0;i<n;i++)text[dst+i]=text[src+i];}
}
static int textlen=0;
static int cursor=0;      /* byte offset */
static int top_line=0;
static char filename[80];
static int modified=0;
static void bios_write(int x,int y,const char*s,int len,int attr){
  struct Regs r; memset(&r,0,sizeof(r));
  r.ax=0x1300; r.bx=attr; r.cx=len; r.dx=(y<<8)|x; r.bp=(u16)s;
  r.ds=my_ds(); r.es=my_ds();
  int10(&r);
}
static int line_start(int pos){
  while(pos>0&&text[pos-1]!='\n')pos--;
  return pos;
}
static int line_end(int pos){
  while(pos<textlen&&text[pos]!='\n')pos++;
  return pos;
}
static int line_no(int pos){
  int n=0,i;
  for(i=0;i<pos;i++)if(text[i]=='\n')n++;
  return n;
}
static int goto_line(int n){
  int pos=0;
  while(n>0&&pos<textlen){if(text[pos]=='\n')n--;pos++;}
  return pos;
}
static void draw(void){
  int row;
  int pos=goto_line(top_line);
  char status[96];
  for(row=0;row<24;row++){
    char buf[80]; int i=0;
    while(pos<textlen&&text[pos]!='\n'&&i<79){
      buf[i++]=text[pos++];
    }
    while(pos<textlen&&text[pos]!='\n')pos++;
    if(pos<textlen)pos++;
    while(i<80)buf[i++]=' ';
    bios_write(0,row,buf,80,0x07);
  }
  {int i;
   for(i=0;i<80;i++)status[i]=' ';
   status[80]=0;
   memcpy(status," AMDesk EDIT  ",14);
   memcpy(status+14,filename,slen(filename)<40?slen(filename):40);
   if(modified)memcpy(status+56,"*modified*",10);
   memcpy(status+68,"F2=Save Esc=Exit",16);
   bios_write(0,24,status,80,0x70);
  }
  {int ln=line_no(cursor);
   int col=cursor-line_start(cursor);
   if(col>79)col=79;
   gotoxy(col,ln-top_line);
  }
}
static void insert_char(char c){
  if(textlen>=32760)return;
  memmove_(cursor+1,cursor,textlen-cursor);
  text[cursor++]=c;
  textlen++;
  modified=1;
}
static void delete_at(int pos){
  if(pos<0||pos>=textlen)return;
  memmove_(pos,pos+1,textlen-pos-1);
  textlen--;
  modified=1;
}
static int save(void){
  int h=dos_create(filename);
  int i;
  if(h<0)return -1;
  /* write with CRLF */
  for(i=0;i<textlen;){
    char buf[512]; int n=0;
    while(i<textlen&&n<510){
      if(text[i]=='\n')buf[n++]='\r';
      buf[n++]=text[i++];
    }
    if(dos_write(h,buf,n)<n){dos_close(h);return -1;}
  }
  dos_close(h);
  modified=0;
  return 0;
}
int main(void){
  char*args=cmdtail();
  int h;
  if(!args[0]){
    puts_("Syntax: EDIT filename\n");
    return 1;
  }
  scopy(filename,args);
  h=dos_open(filename,0);
  if(h>=0){
    int n=dos_read(h,text,sizeof(text)-1);
    int i,o=0;
    dos_close(h);
    if(n<0)n=0;
    for(i=0;i<n;i++){
      if(text[i]=='\r')continue;
      text[o++]=text[i];
    }
    textlen=o;
  } else {
    textlen=0;
  }
  text[textlen]=0;
  cls_();
  for(;;){
    int ln=line_no(cursor);
    int k,scan,ascii;
    if(ln<top_line)top_line=ln;
    if(ln>=top_line+24)top_line=ln-23;
    draw();
    k=getkey(); scan=k>>8; ascii=k&0xff;
    if(ascii==27){
      if(modified){
        char msg[80]; int i;
        for(i=0;i<80;i++)msg[i]=' ';
        memcpy(msg," Save changes? (Y/N/Esc=cancel)",32);
        bios_write(0,24,msg,80,0x70);
        k=getkey();
        if(upc(k&0xff)=='Y'){save();}
        else if((k&0xff)==27)continue;
      }
      break;
    }
    if(scan==0x3c){ /* F2 */
      if(save()){
        char msg[80]; int i;
        for(i=0;i<80;i++)msg[i]=' ';
        memcpy(msg," Cannot save file! Press a key.",31);
        bios_write(0,24,msg,80,0x70);
        getkey();
      }
      continue;
    }
    if(ascii==13){insert_char('\n');continue;}
    if(ascii==8){
      if(cursor>0){cursor--;delete_at(cursor);}
      continue;
    }
    if(ascii==9){insert_char(' ');insert_char(' ');continue;}
    if(ascii==0||ascii==0xe0){
      int ls=line_start(cursor); int col=cursor-ls;
      switch(scan){
        case 0x4b: if(cursor>0)cursor--; break;          /* left */
        case 0x4d: if(cursor<textlen)cursor++; break;    /* right */
        case 0x48: {int p=line_start(ls-1);              /* up */
          if(ls>0){int e=line_end(p);cursor=p+col;if(cursor>e)cursor=e;}
          break;}
        case 0x50: {int e=line_end(cursor);              /* down */
          if(e<textlen){int p=e+1;int e2=line_end(p);
            cursor=p+col;if(cursor>e2)cursor=e2;}
          break;}
        case 0x47: cursor=ls; break;                     /* home */
        case 0x4f: cursor=line_end(cursor); break;       /* end */
        case 0x49: {int n=line_no(cursor)-23;            /* pgup */
          if(n<0)n=0;cursor=goto_line(n);break;}
        case 0x51: cursor=goto_line(line_no(cursor)+23); /* pgdn */
          if(cursor>textlen)cursor=textlen;break;
        case 0x53: delete_at(cursor); break;             /* del */
      }
      continue;
    }
    if(ascii>=32)insert_char((char)ascii);
  }
  cls_();
  return 0;
}
