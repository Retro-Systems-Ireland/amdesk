/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Steve O'Doherty - Retro Systems Ireland */
/* AMDesk OS desktop: GEM-comparable, clean-room, monochrome.
   Two graphics backends, auto-detected:
   - EGA mode 0Fh 640x350 (PC1640 ECD / MDMONO DIP setting)
   - Hercules 720x348 at B000h (PC1640 PC-MD / MDTEXT DIP setting,
     the recommended MD configuration; BIOS stays in mode 7 and
     EGA graphics modes never display there - proven on real
     hardware 2026-12-28, MODETST stages 1-3 cursor-only).
   Force with AMDESK /H (Hercules) or /E (EGA), or GRAPHICS=
   in AMDESK.INI. Drawing convention everywhere: c=1 ink,
   c=0 paper; each backend maps that to its own bit polarity. */
#include "lib.h"
#include "gfxcore.h"

/* ---------- windows ---------- */
#define MAXWIN 6
#define MAXITEMS 40 /* segment space: see manual */
struct Item{char name[13];u8 attr;u32 size;u16 date;u16 time;};
struct Win{
  int used; int type; /*0 folder 1 accessory 2 progman 3 group*/
  int x,y,w,h; int full; int min;
  int sx,sy,sw,sh;
  char title[48];
  char path[80]; /* folder path e.g. C:\AMDESK */
  int count; int sel; int scroll;
  int acc; /*accessory id, or group id for type 3*/
  long calc_acc; long calc_cur; int calc_op; int calc_new;
  int cal_y,cal_m;
};
static struct Win wins[MAXWIN];
static struct Item items[MAXWIN][MAXITEMS];
static int zorder[MAXWIN];
static int active_win=-1;
static char notepad_text[768];
static char notepad_file[80];
static int notepad_len=0;
static int quit_desktop=0;
static void redraw_all(void);
static void redraw_rect(int,int,int,int);
static void redraw_win(int);
static void redraw_menu_area(void);
static void draw_win_direct(int);
static void redraw_title(int);
static void redraw_content(int);
static void open_window_paint(int,int);
static int load_folder(int wi);
static int dialog(const char*title,const char*msg,int ok_cancel,
                  char*input,int input_max);
static const char*dlg_ok_label="OK";
static const char*dlg_cancel_label="Cancel";
static int desk_sel=-1; /* selected desktop icon 0=A 1=C 2=Exit 3=Trash */
static void open_folder(const char*path);
static void open_accessory(int acc);
static void close_window(int wi);
static void bring_front(int wi);
static int is_program(const char*name){
  int l=slen(name);
  return l>4&&(sicmp(name+l-4,".COM")==0||sicmp(name+l-4,".EXE")==0||
               sicmp(name+l-4,".BAT")==0);
}
static int is_text(const char*name){
  int l=slen(name);
  return l>4&&(sicmp(name+l-4,".TXT")==0||sicmp(name+l-4,".INI")==0||
               sicmp(name+l-4,".BAT")==0||sicmp(name+l-4,".SYS")==0&&0);
}
static void sort_items(int wi){
  int i,j;
  for(i=0;i<wins[wi].count;i++)for(j=i+1;j<wins[wi].count;j++){
    struct Item*a=&items[wi][i],*b=&items[wi][j];
    int swap=0;
    int ad=(a->attr&0x10)?0:1,bd=(b->attr&0x10)?0:1;
    if(ad!=bd)swap=ad>bd;
    else if(sort_mode==0)swap=sicmp(a->name,b->name)>0;
    else if(sort_mode==1)swap=a->size<b->size;
    else if(sort_mode==2)swap=((u32)a->date<<16|a->time)<((u32)b->date<<16|b->time);
    else{
      const char*ea=strchr_(a->name,'.');const char*eb=strchr_(b->name,'.');
      swap=sicmp(ea?ea:"",eb?eb:"")>0;
    }
    if(swap){struct Item t=*a;*a=*b;*b=t;}
  }
}
/* Returns 0 ok (empty folder is ok), -1 drive not ready /
   unreadable. Scan is bounded: a corrupt directory or FAT
   loop can never spin here. */
static int load_folder(int wi){
  char pat[96];
  struct Win*w=&wins[wi];
  int scanned=0,rc=0;
  w->count=0;w->sel=-1;w->scroll=0;
  scopy(pat,w->path);
  if(pat[slen(pat)-1]!='\\')scat(pat,"\\");
  scat(pat,"*.*");
  if(dos_findfirst(pat,0x37)==0){
    for(;;){
      if(++scanned>1024)break;
      if(scmp(dta+30,".")!=0&&scmp(dta+30,"..")!=0&&!(dta[21]&0x08)){
        if(w->count<MAXITEMS){
          struct Item*it=&items[wi][w->count++];
          scopy(it->name,dta+30);
          it->attr=dta[21];
          it->size=*(u32*)(dta+26);
          it->time=*(u16*)(dta+22);
          it->date=*(u16*)(dta+24);
        }
      }
      if(dos_findnext()!=0){
        if(dos_error()!=18&&w->count==0)rc=-1;
        break;
      }
    }
  } else if(dos_error()!=18)rc=-1; /* 18 = no files, empty ok */
  sort_items(wi);
  scopy(w->title,w->path);
  return rc;
}
/* Wait (bounded) for the mouse button to come up before disk
   access on a drive-root open, so INT 13h never runs while the
   button is held down. Esc cancels. Keyboard opens skip this. */
static int wait_button_release(void){
  long start;
  if(!(mbtn&1))return 1;
  start=*(long __far*)0x0040006cUL;
  while(mbtn&1){
    mouse_poll();
    if(key_ready()&&((getkey()&0xff)==27))return 0;
    if(*(long __far*)0x0040006cUL-start>54)break; /* ~3s cap */
  }
  return 1;
}
static int alloc_window(void){
  int i;
  for(i=0;i<MAXWIN;i++)if(!wins[i].used){
    memset(&wins[i],0,sizeof(struct Win));
    wins[i].used=1;
    wins[i].x=60+i*24;wins[i].y=50+i*18;
    if(wins[i].y>SH-90)wins[i].y=SH-90;
    wins[i].w=420;wins[i].h=240;
    if(wins[i].h>SH-MENUBAR_H-6)wins[i].h=SH-MENUBAR_H-6;
    wins[i].sel=-1;
    return i;
  }
  return -1;
}
static void bring_front(int wi){
  int i,j;
  for(i=0;i<MAXWIN;i++)if(zorder[i]==wi){
    for(j=i;j<MAXWIN-1;j++)zorder[j]=zorder[j+1];
    zorder[MAXWIN-1]=wi;
    break;
  }
  active_win=wi;
}
static void open_folder(const char*path){
  int i,wi,is_new=0,root_drive;
  root_drive=(path[0]&&path[1]==':'&&path[2]=='\\'&&!path[3]);
  if(root_drive&&!defer_redraw&&!wait_button_release())return;
  wi=-1;
  for(i=0;i<MAXWIN;i++)
    if(wins[i].used&&wins[i].type==0&&sicmp(wins[i].path,path)==0){wi=i;break;}
  if(wi<0){
    wi=alloc_window();
    if(wi<0){
      if(!defer_redraw)
        dialog("AMDesk","No room for another window.\nClose a window first.",0,NULL,0);
      return;
    }
    is_new=1;
    wins[wi].type=0;
    scopy(wins[wi].path,path);
  }
  for(;;){
    int rc;
    if(!defer_redraw)set_hourglass(1);
    rc=load_folder(wi);
    if(!defer_redraw)set_hourglass(0);
    if(rc==0||defer_redraw)break;
    /* Drive not ready: friendly Retry/Cancel, Esc cancels.
       Each attempt is bounded in the kernel, never a hang. */
    snd_error();
    dlg_ok_label="Retry";dlg_cancel_label="Cancel";
    rc=dialog(root_drive?"Drive not ready":"Folder",
      path[0]=='A'?"Drive A: is not ready.\nInsert a disk, then choose\nRetry, or Cancel.":
      path[0]=='C'?"Drive C: cannot be read.\nChoose Retry, or Cancel.":
                   "That folder cannot be read.\nChoose Retry, or Cancel.",
      1,NULL,0);
    dlg_ok_label="OK";dlg_cancel_label="Cancel";
    if(!rc){
      if(is_new){wins[wi].used=0;return;}
      break; /* keep existing window, shown empty */
    }
  }
  {int pa=active_win;int was_min=wins[wi].min;
   wins[wi].min=0;bring_front(wi);open_window_paint(wi,pa);
   if(was_min)redraw_rect(0,SH-70,SW,70);}
}
static const char*acc_names[6]={"Calculator","Clock","Calendar","Notepad","Control Panel","Minefield"};
static const char*group_names[3]={"Main","Accessories","Games"};
struct ProgItem{const char*label;int kind;int id;const char*path;};
/* kind: 0 accessory, 1 folder, 2 launch program, 3 exit to AMDos */
static const struct ProgItem main_items[]={
 {"File Manager",1,0,"C:\\"},{"Control Panel",0,4,NULL},
 {"AMDos Prompt",3,0,NULL},{"Setup",2,0,"A:\\SETUP.COM"},
 {NULL,0,0,NULL}};
static const struct ProgItem acc_items[]={
 {"Calculator",0,0,NULL},{"Clock",0,1,NULL},{"Calendar",0,2,NULL},
 {"Notepad",0,3,NULL},{"Editor",2,0,"C:\\AMDESK\\EDIT.COM"},
 {NULL,0,0,NULL}};
static const struct ProgItem game_items[]={
 {"Minefield",0,5,NULL},{NULL,0,0,NULL}};
static const struct ProgItem*group_items[3]={main_items,acc_items,game_items};
static void open_group(int g);
static void open_progman(void);
static void open_accessory(int acc){
  int i,wi;
  for(i=0;i<MAXWIN;i++)
    if(wins[i].used&&wins[i].type==1&&wins[i].acc==acc){
      {int pa=active_win;bring_front(i);open_window_paint(i,pa);return;}
    }
  wi=alloc_window();
  if(wi<0)return;
  wins[wi].type=1;wins[wi].acc=acc;
  scopy(wins[wi].title,acc_names[acc]);
  if(acc==0){wins[wi].w=220;wins[wi].h=230;wins[wi].calc_new=1;}
  if(acc==1){wins[wi].w=220;wins[wi].h=110;}
  if(acc==2){wins[wi].w=260;wins[wi].h=220;
    {int y,mo,d,h,mi,s;dos_datetime(&y,&mo,&d,&h,&mi,&s);
     wins[wi].cal_y=y;wins[wi].cal_m=mo;}}
  if(acc==3){wins[wi].w=460;wins[wi].h=260;}
  if(acc==4){wins[wi].w=340;wins[wi].h=296;}
  if(acc==5){wins[wi].w=280;wins[wi].h=290;}
  if(wins[wi].h>SH-MENUBAR_H-6)wins[wi].h=SH-MENUBAR_H-6;
  if(wins[wi].y+wins[wi].h>SH)wins[wi].y=SH-wins[wi].h;
  {int pa=active_win;bring_front(wi);open_window_paint(wi,pa);}
}
static void open_group(int g){
  int i,wi;
  for(i=0;i<MAXWIN;i++)
    if(wins[i].used&&wins[i].type==3&&wins[i].acc==g){
      {int pa=active_win;wins[i].min=0;bring_front(i);
       open_window_paint(i,pa);redraw_rect(0,SH-70,SW,70);return;}
    }
  wi=alloc_window();
  if(wi<0)return;
  wins[wi].type=3;wins[wi].acc=g;
  scopy(wins[wi].title,group_names[g]);
  wins[wi].w=380;wins[wi].h=220;
  if(wins[wi].h>SH-MENUBAR_H-6)wins[wi].h=SH-MENUBAR_H-6;
  if(wins[wi].y+wins[wi].h>SH)wins[wi].y=SH-wins[wi].h;
  {int pa=active_win;bring_front(wi);open_window_paint(wi,pa);}
}
static void open_progman(void){
  int i,wi;
  for(i=0;i<MAXWIN;i++)
    if(wins[i].used&&wins[i].type==2){
      {int pa=active_win;wins[i].min=0;bring_front(i);
       open_window_paint(i,pa);redraw_rect(0,SH-70,SW,70);return;}
    }
  wi=alloc_window();
  if(wi<0)return;
  wins[wi].type=2;
  scopy(wins[wi].title,"Program Manager");
  wins[wi].x=70;wins[wi].y=44;
  wins[wi].w=SW-140;if(wins[wi].w>540)wins[wi].w=540;
  wins[wi].h=SH-130;if(wins[wi].h>260)wins[wi].h=260;
  if(wins[wi].h<140)wins[wi].h=140;
  {int pa=active_win;bring_front(wi);open_window_paint(wi,pa);}
}
static void close_window(int wi){
  int ox=wins[wi].x,oy=wins[wi].y,ow=wins[wi].w,oh=wins[wi].h;
  wins[wi].used=0;
  if(active_win==wi){
    int i;active_win=-1;
    for(i=MAXWIN-1;i>=0;i--)
      if(wins[zorder[i]].used&&!wins[zorder[i]].min){active_win=zorder[i];break;}
  }
  redraw_rect(ox,oy,ow+5,oh+5); /* exposed region only */
  if(active_win>=0){
    struct Win*aw=&wins[active_win];
    if(aw->x>=ox+ow+5||aw->x+aw->w<=ox||aw->y>=oy+oh+5||aw->y+19<=oy)
      redraw_title(active_win);
  }
}
/* ---------- drawing ---------- */
static void draw_icon_glyph(int x,int y,int kind){
  /* kind 0 folder 1 program 2 text 3 file 4 drive 5 trash */
  if(kind==0){
    rect(x+2,y+8,28,18,1);
    hline(x+2,y+8,12,1);vline(x+2,y+4,5,1);hline(x+2,y+4,12,1);
    vline(x+14,y+4,5,1);
    {int si=col_ink,sp=col_paper;
     if(gfx_herc==0)set_col(14,6);
     pattern_rect(x+4,y+12,24,12,1);
     set_col(si,sp);}
  } else if(kind==4){
    rect(x+2,y+10,28,14,1);
    rect(x+6,y+14,20,4,1);
    px(x+24,y+21,1);px(x+25,y+21,1);
  } else if(kind==5){
    vline(x+8,y+8,18,1);vline(x+24,y+8,18,1);
    hline(x+8,y+26,17,1);hline(x+5,y+6,23,1);
    vline(x+13,y+11,12,1);vline(x+19,y+11,12,1);
    hline(x+12,y+3,9,1);
  } else {
    rect(x+7,y+2,18,26,1);
    hline(x+18,y+2,7,1);vline(x+18,y+2,7,1);
    if(kind==1){
      draw_text(x+9,y+10,"EXE",1,0);
    } else if(kind==2){
      hline(x+10,y+9,12,1);hline(x+10,y+13,12,1);
      hline(x+10,y+17,12,1);hline(x+10,y+21,8,1);
    } else {
      draw_char(x+12,y+10,'?',1,0);
    }
  }
}
static void draw_icon_label(int cx,int y,const char*name,int fg,int bg);
static int win_has_menu(struct Win*w){return w->type!=1;}
static int win_content_y(struct Win*w){
  return w->y+20+(win_has_menu(w)?18:0);
}
static void draw_desktop_icons(void){
  int i,slot=0;
  set_col(TH.desk_txt,TH.desk);
  /* Windows 3.0 style: drive/trash and minimised windows
     sit as icons along the bottom of the desktop. */
  draw_icon_glyph(16,SH-64,4);
  draw_text_center(32,SH-32,"A:",1,0);
  draw_icon_glyph(96,SH-64,4);
  draw_text_center(112,SH-32,"C:",1,0);
  draw_icon_glyph(198,SH-64,1);
  draw_text_center(214,SH-32,"Exit to",1,0);
  draw_text_center(214,SH-18,"AMDos",1,0);
  draw_icon_glyph(SW-48,SH-64,5);
  draw_text_center(SW-32,SH-32,"Trash",1,0);
  if(desk_sel>=0){
    int sx=desk_sel==0?8:desk_sel==1?88:desk_sel==2?190:SW-56;
    rect(sx,SH-68,48,60,1);
  }
  for(i=0;i<MAXWIN;i++)if(wins[i].used&&wins[i].min){
    int ix=256+slot*80;
    draw_icon_glyph(ix+22,SH-64,wins[i].type==0?0:3);
    draw_icon_label(ix+40,SH-32,wins[i].title,1,0);
    slot++;
  }
}
static const char*menu_names[4]={"Desk","File","View","Options"};
static int menu_x[4]={12,72,132,192};
static int open_menu=-1;
static int menu_sel=0;
static int menu_ax=0,menu_ay=20;
static void draw_menubar(void){
  int i;
  set_col(TH.text,TH.menu_bg);
  fill_rect(0,0,SW,MENUBAR_H,0);
  hline(0,MENUBAR_H-1,SW,1);
  draw_text(12,3,"AMDesk",1,0);
  for(i=0;i<4;i++){
    int x=menu_x[i]+56;
    if(open_menu==i){
      set_col(TH.hilite,TH.hilite_txt);
      fill_rect(x-4,0,text_w(menu_names[i])+8,MENUBAR_H-1,1);
      draw_text(x,3,menu_names[i],0,1);
      set_col(TH.text,TH.menu_bg);
    } else draw_text(x,3,menu_names[i],1,0);
  }
  {int y,mo,d,h,mi,s;char buf[24];
   dos_datetime(&y,&mo,&d,&h,&mi,&s);
   buf[0]=0;
   /* hh:mm */
   {char t[8];t[0]='0'+h/10;t[1]='0'+h%10;t[2]=':';t[3]='0'+mi/10;t[4]='0'+mi%10;t[5]=0;
    draw_text(SW-48,3,t,1,0);}
  }
}
struct MenuItem{const char*label;int id;};
static const struct MenuItem desk_menu[]={
 {"About AMDesk...",1},{"Calculator",2},{"Clock",3},{"Calendar",4},
 {"Notepad",5},{"Control Panel",6},{NULL,0},{"Exit to AMDos",7},{NULL,-1}};
static const struct MenuItem file_menu[]={
 {"Open",10},{"New Folder...",11},{"Rename...",12},{"Duplicate",13},
 {NULL,0},{"Delete (Trash)",14},{"Show Info...",15},{NULL,0},
 {"Format Disk...",16},{"Disk Info...",17},{NULL,-1}};
static const struct MenuItem view_menu[]={
 {"Icon View",20},{"Text View",21},{NULL,0},
 {"Sort by Name",22},{"Sort by Size",23},{"Sort by Date",24},
 {"Sort by Type",25},{NULL,-1}};
static const struct MenuItem opt_menu[]={
 {"Desktop Pattern...",30},{"Mouse Speed...",31},{"Set Date/Time...",32},
 {NULL,0},{"Save Settings",33},{NULL,-1}};
static const struct MenuItem*menus[4]={desk_menu,file_menu,view_menu,opt_menu};
static int menu_width(int m){
  int i,w=0;
  for(i=0;menus[m][i].label||menus[m][i].id==0;i++){
    if(menus[m][i].label){int tw=text_w(menus[m][i].label)+24;if(tw>w)w=tw;}
  }
  return w;
}
static int menu_height(int m){
  int i=0;while(menus[m][i].id!=-1)i++;
  return i*18+4;
}
static void draw_menu(int m){
  int x=menu_ax,y=menu_ay;
  int w=menu_width(m),h=menu_height(m);
  int i;
  set_col(0,TH.work);
  fill_rect(x+3,y+3,w,h,1);
  set_col(TH.text,TH.work);
  fill_rect(x,y,w,h,0);
  rect(x,y,w,h,1);
  for(i=0;menus[m][i].id!=-1;i++){
    int iy=y+2+i*18;
    if(menus[m][i].label){
      if(i==menu_sel){set_col(TH.hilite,TH.hilite_txt);
        fill_rect(x+2,iy,w-4,16,1);
        draw_text(x+10,iy+2,menus[m][i].label,0,1);
        set_col(TH.text,TH.work);}
      else draw_text(x+10,iy+2,menus[m][i].label,1,0);
      if(m==2&&((view_mode==0&&menus[m][i].id==20)||
                (view_mode==1&&menus[m][i].id==21)||
                (sort_mode==0&&menus[m][i].id==22)||
                (sort_mode==1&&menus[m][i].id==23)||
                (sort_mode==2&&menus[m][i].id==24)||
                (sort_mode==3&&menus[m][i].id==25)))
        draw_char(x+2,iy+2,'*',1,0);
    } else hline(x+4,iy+9,w-8,1);
  }
}

static void fmt_size(u32 size,char*buf){
  /* simple decimal */
  char tmp[12];int i=0,j=0;
  if(size==0){scopy(buf,"0");return;}
  while(size){tmp[i++]='0'+(int)(size%10);size/=10;}
  while(i)buf[j++]=tmp[--i];
  buf[j]=0;
}
/* Two-line icon label centred on cx: basename (max 8 chars) on the
   first line, ".EXT" on the second, so e.g. HELLO.COM and HELLO.EXE
   stay distinguishable and no label touches its neighbour. */
static void draw_icon_label(int cx,int y,const char*name,int fg,int bg){
  char base[9];const char*dot=NULL;int i;
  for(i=0;name[i];i++)if(name[i]=='.')dot=name+i;
  if(dot&&dot!=name){
    int n=dot-name;if(n>8)n=8;
    for(i=0;i<n;i++)base[i]=name[i];
    base[n]=0;
    draw_text_center(cx,y,base,fg,bg);
    draw_text_center(cx,y+14,dot,fg,bg);
  } else if(slen(name)>9){
    /* long label: wrap over two centred lines */
    char line[16];int n=slen(name),half=(n+1)/2;
    for(i=0;i<half;i++)line[i]=name[i];
    line[half]=0;
    draw_text_center(cx,y,line,fg,bg);
    draw_text_center(cx,y+14,name+half,fg,bg);
  } else {
    draw_text_center(cx,y,name,fg,bg);
  }
}
static void draw_folder_content(int wi){
  struct Win*w=&wins[wi];
  int cx=w->x+2,cy=win_content_y(w),cw=w->w-18;
  int ch=w->y+w->h-20-cy;
  int i;
  set_col(TH.text,TH.work);
  fill_rect(cx,cy,cw,ch,0);
  if(view_mode==0){
    int cols=cw/ICON_CELL_W; if(cols<1)cols=1;
    for(i=0;i<w->count;i++){
      int idx=i;
      int col=idx%cols,row=idx/cols-w->scroll;
      int ix=cx+4+col*ICON_CELL_W,iy=cy+4+row*ICON_CELL_H;
      struct Item*it=&items[wi][i];
      int kind;
      if(iy<cy||iy+62>cy+ch||ix+ICON_CELL_W<clip_x0||ix>clip_x1)continue;
      kind=(it->attr&0x10)?0:is_program(it->name)?1:is_text(it->name)?2:3;
      if(w->sel==i){
        set_col(TH.hilite,TH.hilite_txt);
        fill_rect(ix,iy-2,ICON_CELL_W-4,ICON_CELL_H-2,1);
        draw_icon_glyph(ix+22,iy,kind);
        draw_icon_label(ix+ICON_CELL_W/2-2,iy+32,it->name,0,1);
        set_col(TH.text,TH.work);
      } else {
        draw_icon_glyph(ix+22,iy,kind);
        draw_icon_label(ix+ICON_CELL_W/2-2,iy+32,it->name,1,0);
      }
    }
  } else {
    int rows=ch/16;
    draw_text(cx+4,cy+1,"Name",1,0);
    draw_text(cx+cw-150,cy+1,"Size",1,0);
    draw_text(cx+cw-80,cy+1,"Date",1,0);
    hline(cx,cy+15,cw,1);
    for(i=0;i<rows;i++){
      int idx=i+w->scroll;
      int iy=cy+16+i*16;
      struct Item*it;
      char buf[24];
      if(idx>=w->count)break;
      it=&items[wi][idx];
      if(w->sel==idx){set_col(TH.hilite,TH.hilite_txt);
        fill_rect(cx,iy,cw,16,1);}
      draw_text(cx+4,iy+1,it->name,w->sel==idx?0:1,w->sel==idx?1:0);
      if(it->attr&0x10)scopy(buf,"<DIR>");
      else fmt_size(it->size,buf);
      draw_text(cx+cw-150,iy+1,buf,w->sel==idx?0:1,w->sel==idx?1:0);
      {unsigned d=it->date;
       buf[0]='0'+(d&31)/10;buf[1]='0'+(d&31)%10;buf[2]='/';
       buf[3]='0'+((d>>5)&15)/10;buf[4]='0'+((d>>5)&15)%10;buf[5]='/';
       {int y=((d>>9)&127)+1980;
        buf[6]='0'+y/1000;buf[7]='0'+(y/100)%10;buf[8]='0'+(y/10)%10;buf[9]='0'+y%10;}
       buf[10]=0;
       draw_text(cx+cw-80,iy+1,buf,w->sel==idx?0:1,w->sel==idx?1:0);
      set_col(TH.text,TH.work);
      }
    }
  }
  /* status line */
  {char buf[64];char num[16];
   fmt_size(w->count,num);
   scopy(buf,num);scat(buf," items  ");
   scat(buf,w->path);
   set_col(TH.text,TH.win);
   fill_rect(w->x+2,w->y+w->h-18,w->w-4,16,0);
   hline(w->x+2,w->y+w->h-18,w->w-4,1);
   draw_text(w->x+6,w->y+w->h-16,buf,1,0);
  }
  /* scrollbar */
  {int sx=w->x+w->w-16,sy=win_content_y(w),sh=w->y+w->h-20-sy;
   set_col(TH.text,TH.win);
   rect(sx,sy,14,sh,1);
   draw_char(sx+3,sy+1,'^',1,0);
   hline(sx,sy+16,14,1);
   draw_char(sx+3,sy+sh-15,'v',1,0);
   hline(sx,sy+sh-17,14,1);
   set_col(TH.win,TH.work);
   pattern_rect(sx+1,sy+17,12,sh-34,1);
   set_col(TH.text,TH.win);
   {int total=w->count;
    int visible=(view_mode==0)?((cw/ICON_CELL_W)*((ch)/ICON_CELL_H)):((ch-16)/16);
    int thumb_h=sh-34;
    if(total>visible&&total>0)thumb_h=(sh-34)*visible/total;
    if(thumb_h<12)thumb_h=12;
    {int maxscroll=total-visible; int ty;
     if(maxscroll<1)maxscroll=1;
     ty=sy+17+((sh-34-thumb_h)*w->scroll)/maxscroll;
     fill_rect(sx+1,ty,12,thumb_h,0);
     rect(sx+1,ty,12,thumb_h,1);
    }
   }
  }
}
static const char*calc_keys="789/456*123-0.=+C";
/* Minefield: 8x8, 10 mines, deterministic layout */
static u8 mine_map[64],mine_shown[64];
static int mine_started=0,mine_over=0,mine_won=0;
static void mine_new(void){
  int i,placed=0;unsigned seed=12345;
  for(i=0;i<64;i++){mine_map[i]=0;mine_shown[i]=0;}
  while(placed<10){
    seed=seed*25173+13849;
    i=(seed>>8)%64;
    if(!mine_map[i]){mine_map[i]=1;placed++;}
  }
  mine_started=1;mine_over=0;mine_won=0;
}
static int mine_near(int idx){
  int x=idx%8,y=idx/8,n=0,dx,dy;
  for(dy=-1;dy<=1;dy++)for(dx=-1;dx<=1;dx++){
    int xx=x+dx,yy=y+dy;
    if(xx>=0&&xx<8&&yy>=0&&yy<8&&mine_map[yy*8+xx])n++;
  }
  return n;
}
static void draw_accessory(int wi){
  struct Win*w=&wins[wi];
  int cx=w->x+2,cy=w->y+20,cw=w->w-4,ch=w->h-22;
  int y,mo,d,h,mi,s;
  dos_datetime(&y,&mo,&d,&h,&mi,&s);
  set_col(TH.text,TH.work);
  fill_rect(cx,cy,cw,ch,0);
  if(w->acc==0){
    char buf[24];int i;
    rect(cx+8,cy+8,cw-16,28,1);
    fmt_size(w->calc_cur<0?(u32)(-w->calc_cur):(u32)w->calc_cur,buf);
    if(w->calc_cur<0){char b2[24];scopy(b2,"-");scat(b2,buf);scopy(buf,b2);}
    draw_text(cx+cw-16-text_w(buf),cy+15,buf,1,0);
    {int bh=(ch-48)/4;if(bh>34)bh=34;if(bh<16)bh=16;
     for(i=0;i<16;i++){
      int col=i%4,row=i/4;
      int bx=cx+8+col*((cw-16)/4),by=cy+44+row*(bh+6);
      int bw=(cw-16)/4-4;
      rect(bx,by,bw,bh,1);
      draw_char(bx+bw/2-4,by+bh/2-7,calc_keys[i],1,0);
     }}
  } else if(w->acc==1){
    char buf[32];
    /* analogue-ish digital clock */
    {int cxm=cx+cw/2,cym=cy+ch/2;
     int i;
     for(i=0;i<60;i++){
       /* tick marks via simple trig table approximation */
     }
     rect(cxm-70,cym-34,140,68,1);
     buf[0]='0'+h/10;buf[1]='0'+h%10;buf[2]=':';
     buf[3]='0'+mi/10;buf[4]='0'+mi%10;buf[5]=':';
     buf[6]='0'+s/10;buf[7]='0'+s%10;buf[8]=0;
     draw_text_center(cxm,cym-20,buf,1,0);
     buf[0]='0'+d/10;buf[1]='0'+d%10;buf[2]='/';
     buf[3]='0'+mo/10;buf[4]='0'+mo%10;buf[5]='/';
     buf[6]='0'+y/1000;buf[7]='0'+(y/100)%10;buf[8]='0'+(y/10)%10;buf[9]='0'+y%10;buf[10]=0;
     draw_text_center(cxm,cym+4,buf,1,0);
    }
  } else if(w->acc==2){
    static const char*mn[12]={"January","February","March","April","May","June",
      "July","August","September","October","November","December"};
    static const int mdays[12]={31,28,31,30,31,30,31,31,30,31,30,31};
    char buf[32];int i;
    int first_dow;int days=mdays[w->cal_m-1];
    if(w->cal_m==2&&((w->cal_y%4==0&&w->cal_y%100!=0)||w->cal_y%400==0))days=29;
    draw_text(cx+8,cy+6,"<",1,0);
    draw_text(cx+cw-16,cy+6,">",1,0);
    scopy(buf,mn[w->cal_m-1]);scat(buf," ");
    {char n[8];fmt_size(w->cal_y,n);scat(buf,n);}
    draw_text_center(cx+cw/2,cy+6,buf,1,0);
    draw_text(cx+14,cy+26,"Su Mo Tu We Th Fr Sa",1,0);
    /* day of week for 1st: Zeller-ish via known algorithm */
    {int yy=w->cal_y,mm=w->cal_m;
     int q=1;int K,J;
     if(mm<3){mm+=12;yy--;}
     K=yy%100;J=yy/100;
     first_dow=(q+(13*(mm+1))/5+K+K/4+J/4+5*J)%7; /*0=Sat*/
     first_dow=(first_dow+6)%7; /*0=Sun*/
    }
    for(i=1;i<=days;i++){
      int idx=first_dow+i-1;
      int col=idx%7,row=idx/7;
      int ix=cx+14+col*32,iy=cy+46+row*(SH<300?15:22);
      char n[4];
      n[0]=i>=10?'0'+i/10:' ';n[1]='0'+i%10;n[2]=0;
      if(i==d&&w->cal_m==mo&&w->cal_y==y){
        set_col(TH.hilite,TH.hilite_txt);
        fill_rect(ix-2,iy-2,24,18,1);
        draw_text(ix,iy,n,0,1);
        set_col(TH.text,TH.work);
      } else draw_text(ix,iy,n,1,0);
    }
  } else if(w->acc==3){
    int i,row=0,col=0;
    draw_text(cx+4,cy+2,notepad_file[0]?notepad_file:"Untitled",1,0);
    hline(cx,cy+17,cw,1);
    for(i=0;i<notepad_len&&row<(ch-44)/16;i++){
      char c=notepad_text[i];
      if(c=='\n'){row++;col=0;continue;}
      if(col<54){draw_char(cx+6+col*8,cy+22+row*16,c,1,0);col++;}
    }
    draw_text(cx+4,cy+ch-16,"Type to edit. Ctrl+S save, Ctrl+O open README",1,0);
  } else if(w->acc==4){
    int i;
    draw_text(cx+10,cy+8,"Desktop pattern:",1,0);
    for(i=0;i<8;i++){
      int bx=cx+10+i*38;
      pattern_rect(bx,cy+28,32,24,i);
      rect(bx,cy+28,32,24,1);
      if(pattern_id==i)rect(bx-2,cy+26,36,28,1);
    }
    draw_text(cx+10,cy+66,"Mouse speed:",1,0);
    rect(cx+120,cy+62,24,22,1);draw_char(cx+128,cy+66,'-',1,0);
    {char n[4];n[0]='0'+mouse_speed;n[1]=0;draw_text(cx+152,cy+66,n,1,0);}
    rect(cx+168,cy+62,24,22,1);draw_char(cx+176,cy+66,'+',1,0);
    draw_text(cx+10,cy+96,"Date/time:",1,0);
    {char buf[32];
     buf[0]='0'+d/10;buf[1]='0'+d%10;buf[2]='/';
     buf[3]='0'+mo/10;buf[4]='0'+mo%10;buf[5]='/';
     buf[6]='0'+y/1000;buf[7]='0'+(y/100)%10;buf[8]='0'+(y/10)%10;buf[9]='0'+y%10;
     buf[10]=' ';buf[11]='0'+h/10;buf[12]='0'+h%10;buf[13]=':';
     buf[14]='0'+mi/10;buf[15]='0'+mi%10;buf[16]=0;
     draw_text(cx+100,cy+96,buf,1,0);
    }
    draw_text(cx+10,cy+120,"Hour -/+   Minute -/+   Day -/+",1,0);
    for(i=0;i<6;i++){
      int bx=cx+10+i*44;
      rect(bx,cy+140,36,24,1);
      draw_char(bx+14,cy+145,i%2?'+':'-',1,0);
    }
    {int dy=SH<300?-82:0;
    draw_text(cx+10,cy+176+dy,"Display:",1,0);
    rect(cx+84,cy+172+dy,150,22,1);
    draw_text(cx+92,cy+176+dy,
      gfx_force==1?"Hercules (PC-MD)":gfx_force==2?"EGA (PC-ECD)":
      gfx_force==3?"CGA (PC-CD)":"Auto-detect",1,0);
    if(SH>=300)draw_text(cx+10,cy+200,"Click Display to change. Saves to AMDESK.INI",1,0);}
    {int dy=SH<300?-118:0;
    draw_text(cx+10,cy+226+dy,"Theme:",1,0);
    rect(cx+220,cy+222+dy,104,20,1);
    draw_text(cx+228,cy+226+dy,sound_on?"Sound: ON":"Sound: OFF",1,0);
    for(i=0;i<5;i++){
      int bx=cx+10+i*64;
      set_col(themes[i].desk_txt,themes[i].desk);
      fill_rect(bx,cy+244+dy,56,20,0);
      set_col(TH.text,TH.work);
      rect(bx,cy+244+dy,56,20,1);
      if(theme_id==i)rect(bx-2,cy+242+dy,60,24,1);
      draw_text_center(bx+28,cy+247+dy,themes[i].name,1,0);
    }}
  } else if(w->acc==5){
    int i,cell=(cw-32)/8;
    if(cell>28)cell=28;
    if(!mine_started)mine_new();
    bevel_rect(cx+8,cy+6,64,22,1);
    draw_text(cx+16,cy+10,"New",1,0);
    draw_text(cx+84,cy+10,mine_over?(mine_won?"You win!":"Boom!"):"Find 10 mines",1,0);
    for(i=0;i<64;i++){
      int ix=cx+16+(i%8)*cell,iy=cy+36+(i/8)*cell;
      if(mine_shown[i]){
        fill_rect(ix,iy,cell-2,cell-2,0);
        rect(ix,iy,cell-2,cell-2,1);
        if(mine_map[i])draw_char(ix+cell/2-4,iy+cell/2-7,'*',1,0);
        else {int n=mine_near(i);
          if(n)draw_char(ix+cell/2-4,iy+cell/2-7,'0'+n,1,0);}
      } else {
        fill_rect(ix,iy,cell-2,cell-2,0);
        bevel_rect(ix,iy,cell-2,cell-2,1);
      }
    }
  }
}
static void draw_arrow(int cx,int cy,int down){
  int i;
  for(i=0;i<6;i++){
    int wdt=down?(11-i*2):(1+i*2);
    int yy=down?cy+i:cy+5-i;
    hline(cx-wdt/2,yy,wdt,1);
  }
}
static const char*win_menu_labels(int type,int i){
  if(type==2)return i==0?"File":i==1?"Options":i==2?"Window":"Help";
  return i==0?"File":i==1?"View":"Options";
}
static void draw_group_content(int wi){
  struct Win*w=&wins[wi];
  int cx=w->x+2,cy=win_content_y(w),cw=w->w-4,ch=w->y+w->h-2-cy;
  int i,cols=cw/ICON_CELL_W;
  if(cols<1)cols=1;
  set_col(TH.text,TH.work);
  fill_rect(cx,cy,cw,ch,0);
  if(w->type==2){
    for(i=0;i<3;i++){
      int ix=cx+8+(i%cols)*ICON_CELL_W,iy=cy+8+(i/cols)*ICON_CELL_H;
      if(w->sel==i){set_col(TH.hilite,TH.hilite_txt);
        fill_rect(ix,iy-2,ICON_CELL_W-4,ICON_CELL_H-2,1);}
      draw_icon_glyph(ix+22,iy,0);
      draw_icon_label(ix+ICON_CELL_W/2-2,iy+32,group_names[i],
                      w->sel==i?0:1,w->sel==i?1:0);
      set_col(TH.text,TH.work);
    }
    draw_text(cx+8,cy+ch-18,
      "Double-click a group. Desk menu for accessories.",1,0);
  } else {
    const struct ProgItem*items=group_items[w->acc];
    for(i=0;items[i].label;i++){
      int ix=cx+8+(i%cols)*ICON_CELL_W,iy=cy+8+(i/cols)*ICON_CELL_H;
      if(w->sel==i){set_col(TH.hilite,TH.hilite_txt);
        fill_rect(ix,iy-2,ICON_CELL_W-4,ICON_CELL_H-2,1);}
      draw_icon_glyph(ix+22,iy,items[i].kind==1?0:1);
      draw_icon_label(ix+ICON_CELL_W/2-2,iy+32,items[i].label,
                      w->sel==i?0:1,w->sel==i?1:0);
      set_col(TH.text,TH.work);
    }
  }
}
static void draw_window(int wi){
  struct Win*w=&wins[wi];
  int active=(wi==active_win);
  set_col(0,TH.win);
  fill_rect(w->x+4,w->y+4,w->w,w->h,1);       /* shadow */
  set_col(TH.text,TH.win);
  fill_rect(w->x,w->y,w->w,w->h,0);
  bevel_rect(w->x,w->y,w->w,w->h,1);
  rect(w->x+2,w->y+2,w->w-4,w->h-4,1);
  /* title bar: centred title, system-menu box left,
     minimise/maximise arrow buttons right (Win 3.0 spirit) */
  if(active){
    set_col(TH.title,TH.title_txt);
    fill_rect(w->x+3,w->y+3,w->w-6,15,1);
    draw_text_center(w->x+w->w/2,w->y+4,w->title,0,1);
  } else {
    set_col(TH.win,8);
    pattern_rect(w->x+3,w->y+3,w->w-6,15,1);
    {int tw=text_w(w->title)+12;
     set_col(TH.text,TH.win);
     fill_rect(w->x+w->w/2-tw/2,w->y+3,tw,15,0);
     draw_text_center(w->x+w->w/2,w->y+4,w->title,1,0);
    }
  }
  set_col(TH.text,TH.win);
  fill_rect(w->x+3,w->y+3,18,15,0);
  bevel_rect(w->x+3,w->y+3,18,15,1);
  hline(w->x+7,w->y+10,10,1);                 /* system menu dash */
  fill_rect(w->x+w->w-39,w->y+3,18,15,0);
  bevel_rect(w->x+w->w-39,w->y+3,18,15,1);
  draw_arrow(w->x+w->w-30,w->y+7,1);          /* minimise */
  fill_rect(w->x+w->w-21,w->y+3,18,15,0);
  bevel_rect(w->x+w->w-21,w->y+3,18,15,1);
  draw_arrow(w->x+w->w-12,w->y+7,0);          /* maximise */
  hline(w->x+2,w->y+18,w->w-4,1);
  if(clip_y1<=w->y+19)return; /* title-only repaint */
  if(win_has_menu(w)){
    int i,n=(w->type==2)?4:3;
    set_col(TH.text,TH.win);
    fill_rect(w->x+3,w->y+19,w->w-6,17,0);
    for(i=0;i<n;i++)
      draw_text(w->x+10+i*64,w->y+21,win_menu_labels(w->type,i),1,0);
    hline(w->x+2,w->y+36,w->w-4,1);
  }
  if(w->type==0)draw_folder_content(wi);
  else if(w->type==1)draw_accessory(wi);
  else draw_group_content(wi);
  /* resize corner */
  hline(w->x+w->w-12,w->y+w->h-4,10,1);
  hline(w->x+w->w-8,w->y+w->h-8,6,1);
}
static int clip_hit(int x,int y,int w,int h){
  return x<clip_x1&&x+w>clip_x0&&y<clip_y1&&y+h>clip_y0;
}
/* Occlusion-aware damaged-region repaint. The damaged rect is
   split by subtracting covering windows: background is painted
   only where no window covers it, and each window only where
   no window above it covers it. Closing/minimising a window
   therefore repaints just the exposed region, once, instead
   of sweeping background + every overlapping window over the
   same pixels. Full redraw is for genuine scene changes. */
struct DRect{int x,y,w,h;};
static int rect_subtract(struct DRect*list,int n,int rx,int ry,int rw,int rh){
  int i=0;
  while(i<n){
    struct DRect r=list[i];
    int ix0=r.x>rx?r.x:rx,iy0=r.y>ry?r.y:ry;
    int ix1=r.x+r.w<rx+rw?r.x+r.w:rx+rw;
    int iy1=r.y+r.h<ry+rh?r.y+r.h:ry+rh;
    if(ix0>=ix1||iy0>=iy1){i++;continue;}
    /* remove r, add up to 4 strips around the intersection */
    list[i]=list[--n];
    if(iy0>r.y&&n<24){list[n].x=r.x;list[n].y=r.y;
      list[n].w=r.w;list[n].h=iy0-r.y;n++;}
    if(iy1<r.y+r.h&&n<24){list[n].x=r.x;list[n].y=iy1;
      list[n].w=r.w;list[n].h=r.y+r.h-iy1;n++;}
    if(ix0>r.x&&n<24){list[n].x=r.x;list[n].y=iy0;
      list[n].w=ix0-r.x;list[n].h=iy1-iy0;n++;}
    if(ix1<r.x+r.w&&n<24){list[n].x=ix1;list[n].y=iy0;
      list[n].w=r.x+r.w-ix1;list[n].h=iy1-iy0;n++;}
  }
  return n;
}
static void redraw_rect(int x,int y,int w,int h){
  struct DRect dmg[24];int nd,i,j;
  if(defer_redraw)return;
  if(x<0){w+=x;x=0;}
  if(y<0){h+=y;y=0;}
  if(x+w>SW)w=SW-x;
  if(y+h>SH)h=SH-y;
  if(w<=0||h<=0)return;
  cursor_hide();
  /* background: damage minus every visible window */
  dmg[0].x=x;dmg[0].y=y;dmg[0].w=w;dmg[0].h=h;nd=1;
  for(i=0;i<MAXWIN;i++){
    struct Win*ww=&wins[i];
    if(ww->used&&!ww->min)
      nd=rect_subtract(dmg,nd,ww->x,ww->y,ww->w+5,ww->h+5);
  }
  if(y<MENUBAR_H)nd=rect_subtract(dmg,nd,0,0,SW,MENUBAR_H);
  for(i=0;i<nd;i++){
    clip_x0=dmg[i].x;clip_y0=dmg[i].y;
    clip_x1=dmg[i].x+dmg[i].w;clip_y1=dmg[i].y+dmg[i].h;
    if(clip_y1>MENUBAR_H){
      set_col(TH.desk2,TH.desk);
      pattern_rect(0,MENUBAR_H,SW,SH-MENUBAR_H,pattern_id);
      if(clip_hit(SW/2-120,SH/2-140,240,220))draw_wallpaper();
      if(clip_y1>SH-80)draw_desktop_icons();
    }
  }
  /* windows bottom-to-top, each minus windows above it */
  for(i=0;i<MAXWIN;i++){
    int wi=zorder[i];struct Win*ww=&wins[wi];
    int ix0,iy0,ix1,iy1;
    if(!ww->used||ww->min)continue;
    ix0=ww->x>x?ww->x:x;iy0=ww->y>y?ww->y:y;
    ix1=ww->x+ww->w+5<x+w?ww->x+ww->w+5:x+w;
    iy1=ww->y+ww->h+5<y+h?ww->y+ww->h+5:y+h;
    if(ix0>=ix1||iy0>=iy1)continue;
    dmg[0].x=ix0;dmg[0].y=iy0;dmg[0].w=ix1-ix0;dmg[0].h=iy1-iy0;nd=1;
    for(j=i+1;j<MAXWIN;j++){
      struct Win*ab=&wins[zorder[j]];
      if(ab->used&&!ab->min)
        nd=rect_subtract(dmg,nd,ab->x,ab->y,ab->w+5,ab->h+5);
    }
    for(j=0;j<nd;j++){
      clip_x0=dmg[j].x;clip_y0=dmg[j].y;
      clip_x1=dmg[j].x+dmg[j].w;clip_y1=dmg[j].y+dmg[j].h;
      draw_window(wi);
    }
  }
  if(y<MENUBAR_H){
    clip_x0=x;clip_y0=y;clip_x1=x+w;
    clip_y1=y+h<MENUBAR_H?y+h:MENUBAR_H;
    draw_menubar();
  }
  if(open_menu>=0&&clip_hit(menu_ax,menu_ay,260,220)){
    clip_x0=x;clip_y0=y;clip_x1=x+w;clip_y1=y+h;
    if(clip_hit(menu_ax,menu_ay,menu_width(open_menu)+4,
                menu_height(open_menu)+4))
      draw_menu(open_menu);
  }
  clip_x0=0;clip_y0=0;clip_x1=SW;clip_y1=SH;
  cursor_show();
}
static void redraw_all(void){redraw_rect(0,0,SW,SH);}
static void redraw_win(int wi){
  struct Win*w=&wins[wi];
  redraw_rect(w->x,w->y,w->w+5,w->h+5);
}
static void redraw_menu_area(void){
  redraw_rect(56,0,440,MENUBAR_H);
}
static void menu_paint(void){
  if(open_menu<0)return;
  cursor_hide();
  clip_x0=menu_ax;clip_y0=menu_ay;
  clip_x1=menu_ax+menu_width(open_menu)+4;
  clip_y1=menu_ay+menu_height(open_menu)+4;
  draw_menu(open_menu);
  clip_x0=0;clip_y0=0;clip_x1=SW;clip_y1=SH;
  cursor_show();
}
static void menu_erase(void){
  if(open_menu<0)return;
  redraw_rect(menu_ax,menu_ay,menu_width(open_menu)+4,
              menu_height(open_menu)+4);
}
static void menu_switch(int m,int x,int y){
  if(open_menu>=0&&open_menu!=m)menu_erase();
  open_menu=m;menu_ax=x;menu_ay=y;menu_sel=0;
  redraw_rect(56,0,440,MENUBAR_H);
  if(m>=0)menu_paint();
}
/* Paint a front window directly: no background pattern, no
   underlying windows, no wallpaper - just the window itself.
   This is the folder-open fast path. */
static void draw_win_direct(int wi){
  struct Win*w=&wins[wi];
  if(defer_redraw||!w->used||w->min)return;
  cursor_hide();
  clip_x0=w->x;clip_y0=w->y;
  clip_x1=w->x+w->w+5;clip_y1=w->y+w->h+5;
  if(clip_x1>SW)clip_x1=SW;
  if(clip_y1>SH)clip_y1=SH;
  draw_window(wi);
  clip_x0=0;clip_y0=0;clip_x1=SW;clip_y1=SH;
  cursor_show();
}
static void redraw_title(int wi){
  struct Win*w;
  if(wi<0||defer_redraw)return;
  w=&wins[wi];
  if(!w->used||w->min)return;
  cursor_hide();
  clip_x0=w->x;clip_y0=w->y;clip_x1=w->x+w->w;clip_y1=w->y+19;
  draw_window(wi);
  clip_x0=0;clip_y0=0;clip_x1=SW;clip_y1=SH;
  cursor_show();
}
static void redraw_content(int wi){
  struct Win*w=&wins[wi];
  if(defer_redraw||!w->used||w->min)return;
  cursor_hide();
  clip_x0=w->x+2;clip_y0=win_content_y(w);
  clip_x1=w->x+w->w-2;clip_y1=w->y+w->h-2;
  if(w->type==0)draw_folder_content(wi);
  else if(w->type==1)draw_accessory(wi);
  else draw_group_content(wi);
  clip_x0=0;clip_y0=0;clip_x1=SW;clip_y1=SH;
  cursor_show();
}
static void open_window_paint(int wi,int prev){
  if(defer_redraw)return;
  if(prev>=0&&prev!=wi)redraw_title(prev);
  draw_win_direct(wi);
}

/* ---------- dialogs ---------- */
static int dialog(const char*title,const char*msg,int ok_cancel,
                  char*input,int input_max){
  int w=400,h=input?150:130;
  int x=(SW-w)/2,y=(SH-h)/2;
  int result=0;
  cursor_hide();
  set_col(0,TH.work);
  fill_rect(x+4,y+4,w,h,1);
  set_col(TH.text,TH.work);
  fill_rect(x,y,w,h,0);
  rect(x,y,w,h,1);
  set_col(TH.title,TH.title_txt);
  fill_rect(x+1,y+1,w-2,17,1);
  draw_text_center(x+w/2,y+2,title,0,1);
  set_col(TH.text,TH.work);
  {int ly=y+30;const char*p=msg;
   while(*p){
     char line[48];int i=0;
     while(*p&&*p!='\n'&&i<46)line[i++]=*p++;
     line[i]=0;
     if(*p=='\n')p++;
     draw_text(x+16,ly,line,1,0);
     ly+=18;
   }
  }
  if(input){
    rect(x+16,y+h-72,w-32,26,1);
    draw_text(x+22,y+h-66,input,1,0);
  }
  rect(x+w-190,y+h-36,80,24,1);
  draw_text_center(x+w-150,y+h-31,dlg_ok_label,1,0);
  if(ok_cancel){
    rect(x+w-96,y+h-36,80,24,1);
    draw_text_center(x+w-56,y+h-31,dlg_cancel_label,1,0);
  }
  cursor_show();
  for(;;){
    sound_poll();
    mouse_poll();cursor_update();
    if(key_ready()){
      int k=getkey();int a=k&0xff;
      if(a==13){result=1;break;}
      if(a==27){result=0;break;}
      if(input){
        int l=slen(input);
        if(a==8&&l>0){input[l-1]=0;}
        else if(a>=32&&l<input_max-1){input[l]=a;input[l+1]=0;}
        cursor_hide();
        fill_rect(x+17,y+h-71,w-34,24,0);
        draw_text(x+22,y+h-66,input,1,0);
        cursor_show();
      }
    }
    if((mbtn&1)&&!(mbtn_prev&1)){
      if(mx>=x+w-190&&mx<x+w-110&&my>=y+h-36&&my<y+h-12){result=1;break;}
      if(ok_cancel&&mx>=x+w-96&&mx<x+w-16&&my>=y+h-36&&my<y+h-12){result=0;break;}
    }
  }
  redraw_rect(x,y,w+5,h+5); /* exposed dialog region only */
  return result;
}
static void info_dialog(const char*title,const char*msg){
  dialog(title,msg,0,NULL,0);
}
static void error_dialog(const char*title,const char*msg){
  snd_error();
  dialog(title,msg,0,NULL,0);
}
/* ---------- file operations ---------- */
static void join_path(char*out,const char*dir,const char*name){
  scopy(out,dir);
  if(out[slen(out)-1]!='\\')scat(out,"\\");
  scat(out,name);
}
static int copy_recursive(const char*src,const char*dst,int is_dir){
  if(!is_dir)return copy_file(src,dst);
  dos_mkdir(dst);
  {char pat[96];char saved[64];
   scopy(pat,src);scat(pat,"\\*.*");
   if(dos_findfirst(pat,0x37))return 0;
   for(;;){
     char name[16];u8 attr=dta[21];
     scopy(name,dta+30);
     memcpy(saved,dta,64);
     if(scmp(name,".")&&scmp(name,"..")&&!(attr&0x08)){
       char s[96],d[96];
       join_path(s,src,name);join_path(d,dst,name);
       copy_recursive(s,d,attr&0x10);
     }
     memcpy(dta,saved,64);dos_set_dta(dta);
     if(dos_findnext())break;
   }
  }
  return 0;
}
static int delete_recursive(const char*path,int is_dir){
  if(!is_dir)return dos_delete(path);
  {char pat[96];char saved[64];
   scopy(pat,path);scat(pat,"\\*.*");
   if(dos_findfirst(pat,0x37)==0){
     for(;;){
       char name[16];u8 attr=dta[21];
       scopy(name,dta+30);
       memcpy(saved,dta,64);
       if(scmp(name,".")&&scmp(name,"..")){
         char s[96];join_path(s,path,name);
         delete_recursive(s,attr&0x10);
       }
       memcpy(dta,saved,64);dos_set_dta(dta);
       if(dos_findnext())break;
     }
   }
  }
  return dos_rmdir(path);
}
static void save_settings(void){
  int h;
  char buf[256];
  h=dos_create("C:\\AMDESK\\AMDESK.INI");
  if(h<0)h=dos_create("A:\\AMDESK.INI");
  if(h<0)return;
  scopy(buf,"; AMDesk settings - hand-editable\r\n");
  scat(buf,"PATTERN=");{char n[4];n[0]='0'+pattern_id;n[1]=0;scat(buf,n);}
  scat(buf,"\r\nMOUSE_SPEED=");{char n[4];n[0]='0'+mouse_speed;n[1]=0;scat(buf,n);}
  scat(buf,"\r\nVIEW=");scat(buf,view_mode?"TEXT":"ICONS");
  scat(buf,"\r\nSORT=");
  scat(buf,sort_mode==0?"NAME":sort_mode==1?"SIZE":sort_mode==2?"DATE":"TYPE");
  scat(buf,"\r\nDISPLAY=");
  scat(buf,gfx_force==1?"HERCULES":gfx_force==2?"EGA":
           gfx_force==3?"CGA":"AUTO");
  scat(buf,"\r\nTHEME=");scat(buf,TH.ini);
  scat(buf,"\r\nSOUND=");scat(buf,sound_on?"ON":"OFF");
  scat(buf,"\r\nBOOT=");scat(buf,boot_default_dos?"DOS":"DESK");
  scat(buf,"\r\nBOOTTIME=");
  {char n[4];n[0]='0'+boot_time/10;n[1]='0'+boot_time%10;n[2]=0;
   scat(buf,n);}
  scat(buf,"\r\n");
  dos_write(h,buf,slen(buf));
  dos_close(h);
}
static void load_settings(void){
  int h=dos_open("C:\\AMDESK\\AMDESK.INI",0);
  char buf[512];int n;
  if(h<0)h=dos_open("A:\\AMDESK.INI",0);
  if(h<0)return;
  n=dos_read(h,buf,sizeof(buf)-1);
  dos_close(h);
  if(n<=0)return;
  buf[n]=0;
  {char*p=buf;
   while(*p){
     if(snicmp(p,"PATTERN=",8)==0)pattern_id=p[8]-'0';
     if(snicmp(p,"MOUSE_SPEED=",12)==0)mouse_speed=p[12]-'0';
     if(snicmp(p,"VIEW=TEXT",9)==0)view_mode=1;
     if(snicmp(p,"SORT=SIZE",9)==0)sort_mode=1;
     if(snicmp(p,"SORT=DATE",9)==0)sort_mode=2;
     if(snicmp(p,"SORT=TYPE",9)==0)sort_mode=3;
     if(snicmp(p,"DISPLAY=HERCULES",16)==0)gfx_force=1;
     if(snicmp(p,"DISPLAY=EGA",11)==0)gfx_force=2;
     if(snicmp(p,"DISPLAY=CGA",11)==0)gfx_force=3;
     if(snicmp(p,"DISPLAY=AUTO",12)==0)gfx_force=0;
     if(snicmp(p,"SOUND=OFF",9)==0)sound_on=0;
     if(snicmp(p,"SOUND=ON",8)==0)sound_on=1;
     if(snicmp(p,"THEME=",6)==0){
       int ti;for(ti=0;ti<5;ti++)
         if(snicmp(p+6,themes[ti].ini,slen(themes[ti].ini))==0)
           theme_id=ti;
     }
     if(snicmp(p,"GRAPHICS=HERC",13)==0)gfx_force=1;
     if(snicmp(p,"GRAPHICS=EGA",12)==0)gfx_force=2;
     if(snicmp(p,"GRAPHICS=CGA",12)==0)gfx_force=3;
     if(snicmp(p,"BOOTTIME=",9)==0){
       boot_time=0;
       if(p[9]>='0'&&p[9]<='9')boot_time=p[9]-'0';
       if(p[10]>='0'&&p[10]<='9')boot_time=boot_time*10+(p[10]-'0');
     }
     else if(snicmp(p,"BOOT=DOS",8)==0)boot_default_dos=1;
     else if(snicmp(p,"BOOT=DESK",9)==0)boot_default_dos=0;
     while(*p&&*p!='\n')p++;
     if(*p)p++;
   }
  }
  if(boot_time<0||boot_time>99)boot_time=30;
  if(pattern_id<0||pattern_id>7)pattern_id=2;
  if(mouse_speed<1||mouse_speed>5)mouse_speed=2;
}
static void launch_program(const char*path){
  set_hourglass(1);
  tone_stop();
  cursor_hide();
  amstrad_mouse_remove();
  gfx_text();
  cls_();
  printf_("Running %s ...\n",path);
  shrink_self(0x1100); /* PSP+64K segment: fits 512K PC1512 */
  if(dos_exec(path,"")){
    printf_("Cannot run %s\n",path);
    puts_("Press a key to return to AMDesk.");
    getkey();
  }
  gfx_init();
  amstrad_mouse_install();
  cursor_hourglass=0;
  redraw_all();
}
static void open_item(int wi,int idx){
  struct Item*it=&items[wi][idx];
  char path[96];
  join_path(path,wins[wi].path,it->name);
  if(it->attr&0x10){open_folder(path);return;}
  if(is_program(it->name)){launch_program(path);return;}
  if(is_text(it->name)||1){
    int h=dos_open(path,0);
    notepad_len=0;
    scopy(notepad_file,path);
    if(h>=0){
      int n=dos_read(h,notepad_text,sizeof(notepad_text)-1);
      int i,o=0;
      dos_close(h);
      if(n<0)n=0;
      for(i=0;i<n;i++){
        if(notepad_text[i]=='\r')continue;
        if(notepad_text[i]<32&&notepad_text[i]!='\n'&&notepad_text[i]!='\t')
          notepad_text[i]='.';
        notepad_text[o++]=notepad_text[i];
      }
      notepad_len=o;
      notepad_text[notepad_len]=0;
    }
    open_accessory(3);
  }
}
static void refresh_all_folders(void){
  int i;
  for(i=0;i<MAXWIN;i++)if(wins[i].used&&wins[i].type==0){
    load_folder(i);
    if(!wins[i].min)redraw_content(i);
  }
}
static void menu_action(int id){
  struct Win*w=(active_win>=0)?&wins[active_win]:NULL;
  char buf[256];char input[64];
  switch(id){
    case 1:
      scopy(buf,"AMDesk 1.0\nby Steve O'Doherty - Retro Systems Ireland (C) 2026\n"
        "Open source - GNU GPLv3\nClean-room DOS + desktop for\n"
        "the Amstrad PC1640.\nGraphics: ");
      scat(buf,gfx_herc==1?"Hercules 720x348":gfx_herc==2?"CGA 640x200":"EGA 640x350");
      scat(buf,"\nNot affiliated with Amstrad,\n"
        "Microsoft or Digital Research.");
      info_dialog("About AMDesk",buf);
      break;
    case 2:open_accessory(0);break;
    case 3:open_accessory(1);break;
    case 4:open_accessory(2);break;
    case 5:open_accessory(3);break;
    case 6:open_accessory(4);break;
    case 7:
      if(dialog("Exit to AMDos","Leave the desktop and\nreturn to the AMDos prompt?",1,NULL,0))
        quit_desktop=1;
      break;
    case 10:
      if(w&&w->type==0&&w->sel>=0)open_item(active_win,w->sel);
      break;
    case 11:
      if(w&&w->type==0){
        scopy(input,"NEWDIR");
        if(dialog("New Folder","Folder name:",1,input,sizeof(input))){
          char path[96];join_path(path,w->path,input);
          if(dos_mkdir(path))error_dialog("New Folder","Cannot create folder.");
          refresh_all_folders();
        }
      }
      break;
    case 12:
      if(w&&w->type==0&&w->sel>=0){
        scopy(input,items[active_win][w->sel].name);
        if(dialog("Rename","New name:",1,input,sizeof(input))){
          char oldp[96],newp[96];
          join_path(oldp,w->path,items[active_win][w->sel].name);
          join_path(newp,w->path,input);
          if(dos_rename(oldp,newp))error_dialog("Rename","Cannot rename.");
          refresh_all_folders();
        }
      }
      break;
    case 13:
      if(w&&w->type==0&&w->sel>=0){
        char src[96],dst[96];struct Item*it=&items[active_win][w->sel];
        join_path(src,w->path,it->name);
        scopy(input,it->name);
        if(dialog("Duplicate","Copy to name:",1,input,sizeof(input))){
          join_path(dst,w->path,input);
          if(copy_recursive(src,dst,it->attr&0x10))
            error_dialog("Duplicate","Copy failed.");
          refresh_all_folders();
        }
      }
      break;
    case 14:
      if(w&&w->type==0&&w->sel>=0){
        struct Item*it=&items[active_win][w->sel];
        scopy(buf,"Delete ");scat(buf,it->name);scat(buf,"?");
        if(dialog("Delete",buf,1,NULL,0)){
          char path[96];join_path(path,w->path,it->name);
          if(delete_recursive(path,it->attr&0x10))
            error_dialog("Delete","Delete failed.");
          refresh_all_folders();
        }
      }
      break;
    case 15:
      if(w&&w->type==0&&w->sel>=0){
        struct Item*it=&items[active_win][w->sel];
        char num[16];
        scopy(buf,"Name: ");scat(buf,it->name);scat(buf,"\n");
        scat(buf,(it->attr&0x10)?"Folder\n":"File\n");
        scat(buf,"Size: ");fmt_size(it->size,num);scat(buf,num);
        scat(buf," bytes\nPath: ");scat(buf,w->path);
        info_dialog("Show Info",buf);
      }
      break;
    case 16:
      if(dialog("Format Disk",
          "Format drive A: (720K)?\nALL DATA ON THE DISK\nWILL BE LOST.",1,NULL,0)){
        launch_program("C:\\AMDESK\\FORMAT.COM");
      }
      break;
    case 17:{
      u32 total,freeb;int drv=0;
      if(w&&w->type==0)drv=(w->path[0]=='C')?3:1;
      else drv=1;
      if(dos_diskfree(drv,&total,&freeb)==0){
        char n1[16],n2[16];
        fmt_size(total,n1);fmt_size(freeb,n2);
        scopy(buf,"Drive ");{char t[4];t[0]=drv==3?'C':'A';t[1]=':';t[2]=0;scat(buf,t);}
        scat(buf,"\nTotal: ");scat(buf,n1);scat(buf," bytes\nFree: ");
        scat(buf,n2);scat(buf," bytes");
        info_dialog("Disk Info",buf);
      } else error_dialog("Disk Info","Drive not ready.");
      break;}
    case 20:view_mode=0;refresh_all_folders();break;
    case 21:view_mode=1;refresh_all_folders();break;
    case 22:sort_mode=0;refresh_all_folders();break;
    case 23:sort_mode=1;refresh_all_folders();break;
    case 24:sort_mode=2;refresh_all_folders();break;
    case 25:sort_mode=3;refresh_all_folders();break;
    case 30:open_accessory(4);break;
    case 31:open_accessory(4);break;
    case 32:open_accessory(4);break;
    case 33:save_settings();info_dialog("Settings","Settings saved to AMDESK.INI");break;
  }
}

/* ---------- interaction ---------- */
static int win_at(int x,int y){
  int i;
  for(i=MAXWIN-1;i>=0;i--){
    int wi=zorder[i];struct Win*w=&wins[wi];
    if(w->used&&!w->min&&x>=w->x&&x<w->x+w->w&&y>=w->y&&y<w->y+w->h)return wi;
  }
  return -1;
}
static int item_at(int wi,int x,int y){
  struct Win*w=&wins[wi];
  int cx=w->x+2,cy=win_content_y(w),cw=w->w-18;
  int ch=w->y+w->h-20-cy;
  if(x<cx||x>=cx+cw||y<cy||y>=cy+ch)return -1;
  if(view_mode==0){
    int cols=cw/ICON_CELL_W;if(cols<1)cols=1;
    {int col=(x-cx-4)/ICON_CELL_W,row=(y-cy-4)/ICON_CELL_H;
     int idx=(row+w->scroll)*cols+col;
     if(x<cx+4||y<cy+4||col<0||col>=cols||idx<0||idx>=w->count)return -1;
     return idx;
    }
  } else {
    int row=(y-cy-16)/16;
    int idx=row+w->scroll;
    if(row<0||idx<0||idx>=w->count)return -1;
    return idx;
  }
}
static long tick_count(void){
  return *(long __far*)0x0040006cUL;
}
static void calc_key(struct Win*w,char k){ snd_calc();
  if(k>='0'&&k<='9'){
    if(w->calc_new){w->calc_cur=0;w->calc_new=0;}
    w->calc_cur=w->calc_cur*10+(k-'0');
  } else if(k=='C'){
    w->calc_acc=0;w->calc_cur=0;w->calc_op=0;w->calc_new=1;
  } else if(k=='='||k==13){
    long a=w->calc_acc,b=w->calc_cur;
    switch(w->calc_op){
      case '+':w->calc_cur=a+b;break;
      case '-':w->calc_cur=a-b;break;
      case '*':w->calc_cur=a*b;break;
      case '/':w->calc_cur=b?a/b:0;break;
    }
    w->calc_op=0;w->calc_new=1;
  } else {
    if(w->calc_op&&!w->calc_new){
      long a=w->calc_acc,b=w->calc_cur;
      switch(w->calc_op){
        case '+':w->calc_cur=a+b;break;
        case '-':w->calc_cur=a-b;break;
        case '*':w->calc_cur=a*b;break;
        case '/':w->calc_cur=b?a/b:0;break;
      }
    }
    w->calc_acc=w->calc_cur;
    w->calc_op=k;
    w->calc_new=1;
  }
}
static void accessory_click(int wi,int x,int y){
  struct Win*w=&wins[wi];
  int cx=w->x+2,cy=w->y+20,cw=w->w-4;
  if(w->acc==0){
    int bh=(wins[wi].h-22-48)/4;
    int col=(x-cx-8)/((cw-16)/4);
    int row;
    if(bh>34)bh=34;if(bh<16)bh=16;
    row=(y-cy-44)/(bh+6);
    if(col>=0&&col<4&&row>=0&&row<4){
      calc_key(w,calc_keys[row*4+col]);
      redraw_content(wi);
    }
  } else if(w->acc==5){
    int cell=(cw-32)/8;if(cell>28)cell=28;
    if(x>=cx+8&&x<cx+72&&y>=cy+6&&y<cy+28){mine_new();redraw_content(wi);return;}
    if(!mine_over&&x>=cx+16&&y>=cy+36){
      int col=(x-cx-16)/cell,row=(y-cy-36)/cell;
      if(col>=0&&col<8&&row>=0&&row<8){
        int idx=row*8+col,i,shown=0;
        mine_shown[idx]=1;
        if(mine_map[idx]){mine_over=1;
          for(i=0;i<64;i++)if(mine_map[i])mine_shown[i]=1;
        } else {
          for(i=0;i<64;i++)if(mine_shown[i]&&!mine_map[i])shown++;
          if(shown>=54){mine_over=1;mine_won=1;}
        }
        redraw_content(wi);
      }
    }
  } else if(w->acc==2){
    if(y>=cy&&y<cy+24){
      if(x<cx+30){w->cal_m--;if(w->cal_m<1){w->cal_m=12;w->cal_y--;}}
      if(x>cx+cw-30){w->cal_m++;if(w->cal_m>12){w->cal_m=1;w->cal_y++;}}
      redraw_content(wi);
    }
  } else if(w->acc==4){
    int i;
    for(i=0;i<8;i++){
      int bx=cx+10+i*38;
      if(x>=bx&&x<bx+32&&y>=cy+28&&y<cy+52){
        pattern_id=i;save_settings();redraw_all();return;
      }
    }
    if(y>=cy+62&&y<cy+84){
      if(x>=cx+120&&x<cx+144&&mouse_speed>1)mouse_speed--;
      if(x>=cx+168&&x<cx+192&&mouse_speed<5)mouse_speed++;
      save_settings();redraw_content(wi);return;
    }
    if(y>=cy+(SH<300?104:222)&&y<cy+(SH<300?124:242)&&x>=cx+220&&x<cx+324){
      sound_on=!sound_on;
      if(!sound_on)tone_stop();
      save_settings();redraw_content(wi);
      if(sound_on)snd_click();
      return;
    }
    if(y>=cy+(SH<300?126:244)&&y<cy+(SH<300?146:264)){
      int ti=(x-cx-10)/64;
      if(ti>=0&&ti<5&&x<cx+10+ti*64+56){
        theme_id=ti;save_settings();
        if(gfx_herc==2){ /* CGA two-tone foreground, live */
          outp_(0x3d9,TH.cga_fg);
        }
        if(gfx_herc==0){ /* overscan follows desktop */
          inp_(0x3da);outp_(0x3c0,0x31);outp_(0x3c0,TH.desk);
          outp_(0x3c0,0x20);
        }
        redraw_all();return;
      }
    }
    if(y>=cy+(SH<300?90:172)&&y<cy+(SH<300?112:194)&&x>=cx+84&&x<cx+234){
      int i2;
      gfx_force=(gfx_force+1)%4;
      save_settings();
      cursor_hide();
      gfx_text();
      gfx_detected=0;
      gfx_init();
      if(mx>=SW)mx=SW-1;
      if(my>=SH)my=SH-1;
      for(i2=0;i2<MAXWIN;i++)if(wins[i2].used){
        if(wins[i2].h>SH-MENUBAR_H-6)wins[i2].h=SH-MENUBAR_H-6;
        if(wins[i2].y+wins[i2].h>SH)wins[i2].y=SH-wins[i2].h;
        if(wins[i2].x+wins[i2].w>SW)wins[i2].x=SW-wins[i2].w;
      }
      redraw_all();
      return;
    }
    if(y>=cy+140&&y<cy+164){
      int idx=(x-cx-10)/44;
      int yy,mo,d,h,mi,s;
      dos_datetime(&yy,&mo,&d,&h,&mi,&s);
      if(idx==0)h=(h+23)%24; if(idx==1)h=(h+1)%24;
      if(idx==2)mi=(mi+59)%60; if(idx==3)mi=(mi+1)%60;
      if(idx==4)d=d>1?d-1:31; if(idx==5)d=d<31?d+1:1;
      dos_setdate(yy,mo,d);
      dos_settime(h,mi,s);
      redraw_content(wi);redraw_rect(SW-56,0,56,MENUBAR_H);
    }
  }
}
static void minimise_window(int wi){
  int ox=wins[wi].x,oy=wins[wi].y,ow=wins[wi].w,oh=wins[wi].h;
  wins[wi].min=1;
  if(active_win==wi){
    int i;active_win=-1;
    for(i=MAXWIN-1;i>=0;i--)
      if(wins[zorder[i]].used&&!wins[zorder[i]].min){active_win=zorder[i];break;}
  }
  redraw_rect(ox,oy,ow+5,oh+5);
  {int i,slot=0;
   for(i=0;i<MAXWIN;i++)if(wins[i].used&&wins[i].min){
     if(i==wi)break;slot++;
   }
   redraw_rect(252+slot*80,SH-70,88,70); /* just the new icon */
  }
  if(active_win>=0)redraw_title(active_win);
}
static void maximise_toggle(int wi){
  struct Win*w=&wins[wi];
  int ox=w->x,oy=w->y,ow=w->w,oh=w->h;
  if(w->full){
    w->x=w->sx;w->y=w->sy;w->w=w->sw;w->h=w->sh;w->full=0;
  } else {
    w->sx=w->x;w->sy=w->y;w->sw=w->w;w->sh=w->h;
    w->x=0;w->y=MENUBAR_H;w->w=SW;w->h=SH-MENUBAR_H-70;w->full=1;
  }
  /* exposed strips of old bounds, then window direct */
  if(oy<w->y)redraw_rect(ox,oy,ow+5,w->y-oy);
  if(oy+oh>w->y+w->h)redraw_rect(ox,w->y+w->h,ow+5,oy+oh-(w->y+w->h)+5);
  if(ox<w->x)redraw_rect(ox,oy,w->x-ox,oh+5);
  if(ox+ow>w->x+w->w)redraw_rect(w->x+w->w,oy,ox+ow-(w->x+w->w)+5,oh+5);
  draw_win_direct(wi);
}
static void group_item_open(int wi,int idx){
  struct Win*w=&wins[wi];
  if(w->type==2){open_group(idx);return;}
  {const struct ProgItem*it=&group_items[w->acc][idx];
   if(it->kind==0)open_accessory(it->id);
   else if(it->kind==1)open_folder(it->path);
   else if(it->kind==3)quit_desktop=1;
   else launch_program(it->path);
  }
}
/* ---------- right-click context menus ----------
   Painted directly (no scene), dismissed by repainting only
   the exposed rectangle underneath. Amstrad right button,
   F9 or Shift+F10 at the cursor. */
static int ctx_kind=0; /*0 none 1 desktop 2 file 3 title 4 prog 5 icon*/
static int ctx_x=0,ctx_y=0,ctx_win=-1,ctx_idx=-1,ctx_sel=0;
static char ctx_sound_label[16];
static const char*ctx_items[5];
static int ctx_n=0;
#define CTX_W 208
static int ctx_h(void){return ctx_n*18+4;}
static void ctx_build(void){
  int i;for(i=0;i<5;i++)ctx_items[i]=NULL;
  if(ctx_kind==1){
    ctx_items[0]="Open Program Manager";
    ctx_items[1]="Control Panel / Themes";
    scopy(ctx_sound_label,sound_on?"Sound: ON":"Sound: OFF");
    ctx_items[2]=ctx_sound_label;
    ctx_items[3]="Exit to AMDos";ctx_n=4;
  } else if(ctx_kind==2){
    ctx_items[0]="Open";ctx_items[1]="Delete to Trash";
    ctx_items[2]="Properties";ctx_n=3;
  } else if(ctx_kind==3){
    ctx_items[0]="Restore";ctx_items[1]="Minimise";
    ctx_items[2]="Maximise";ctx_items[3]="Close";ctx_n=4;
  } else {
    ctx_items[0]="Open";ctx_items[1]="Properties";ctx_n=2;
  }
}
static void ctx_draw_row(int i){
  int iy=ctx_y+2+i*18;
  cursor_hide();
  clip_x0=ctx_x;clip_y0=iy;clip_x1=ctx_x+CTX_W;clip_y1=iy+18;
  if(i==ctx_sel){set_col(TH.hilite,TH.hilite_txt);
    fill_rect(ctx_x+2,iy,CTX_W-4,16,1);
    draw_text(ctx_x+10,iy+2,ctx_items[i],0,1);}
  else {set_col(TH.text,TH.work);
    fill_rect(ctx_x+2,iy,CTX_W-4,16,0);
    draw_text(ctx_x+10,iy+2,ctx_items[i],1,0);}
  clip_x0=0;clip_y0=0;clip_x1=SW;clip_y1=SH;
  cursor_show();
}
static void ctx_open(int kind,int x,int y,int wi,int idx){
  int i;
  ctx_kind=kind;ctx_win=wi;ctx_idx=idx;ctx_sel=0;
  ctx_build();
  if(x+CTX_W>SW)x=SW-CTX_W;
  if(y+ctx_h()>SH)y=SH-ctx_h();
  if(x<0)x=0;if(y<MENUBAR_H)y=MENUBAR_H;
  ctx_x=x;ctx_y=y;
  snd_click();
  cursor_hide();
  clip_x0=x;clip_y0=y;clip_x1=x+CTX_W+4;clip_y1=y+ctx_h()+4;
  set_col(0,TH.work);fill_rect(x+3,y+3,CTX_W,ctx_h(),1);
  set_col(TH.text,TH.work);fill_rect(x,y,CTX_W,ctx_h(),0);
  rect(x,y,CTX_W,ctx_h(),1);
  clip_x0=0;clip_y0=0;clip_x1=SW;clip_y1=SH;
  cursor_show();
  for(i=0;i<ctx_n;i++)ctx_draw_row(i);
}
static void ctx_close(void){
  int x=ctx_x,y=ctx_y,h=ctx_h();
  if(!ctx_kind)return;
  ctx_kind=0;
  redraw_rect(x,y,CTX_W+4,h+4); /* exposed region only */
}
static void ctx_action(int sel){
  int kind=ctx_kind,wi=ctx_win,idx=ctx_idx;
  snd_menu();
  ctx_close(); /* exposed region only, then act */
  if(kind==1){
    if(sel==0)open_progman();
    else if(sel==1)open_accessory(4);
    else if(sel==2){sound_on=!sound_on;
      if(!sound_on)tone_stop();save_settings();
      if(sound_on)snd_click();}
    else if(sel==3){
      if(dialog("Exit to AMDos","Leave the desktop and\nreturn to the AMDos prompt?",1,NULL,0))
        quit_desktop=1;
    }
  } else if(kind==3){
    if(wi<0||!wins[wi].used)return;
    if(sel==0){wins[wi].min=0;
      if(wins[wi].full)maximise_toggle(wi);
      else draw_win_direct(wi);}
    else if(sel==1)minimise_window(wi);
    else if(sel==2)maximise_toggle(wi);
    else if(sel==3)close_window(wi);
  } else if(kind==2){
    struct Item*it;
    char path[96],buf[256],num[16];
    if(wi<0||idx<0||idx>=wins[wi].count)return;
    it=&items[wi][idx];
    join_path(path,wins[wi].path,it->name);
    if(sel==0)open_item(wi,idx);
    else if(sel==1){
      if(sicmp(it->name,"AMDESK.SYS")==0||
         sicmp(it->name,"CONFIG.SYS")==0||
         sicmp(it->name,"AUTOEXEC.BAT")==0){
        error_dialog("Trash","That is a system file.\nIt cannot be deleted here.");
        return;
      }
      scopy(buf,"Delete ");scat(buf,it->name);scat(buf,"?");
      if(dialog("Trash",buf,1,NULL,0)){
        if(delete_recursive(path,it->attr&0x10))
          error_dialog("Trash","Delete failed.");
        refresh_all_folders();
      }
    } else {
      scopy(buf,"Name: ");scat(buf,it->name);scat(buf,"\n");
      scat(buf,(it->attr&0x10)?"Folder\n":"File\n");
      scat(buf,"Size: ");fmt_size(it->size,num);scat(buf,num);
      scat(buf," bytes\nPath: ");scat(buf,wins[wi].path);
      info_dialog("Properties",buf);
    }
  } else if(kind==4){
    if(sel==0)group_item_open(wi,idx);
    else info_dialog("Properties",
      "AMDesk program item.\nDouble-click or Open to run.");
  } else if(kind==5){
    if(sel==0){
      if(idx==0)open_folder("A:\\");
      else if(idx==1)open_folder("C:\\");
      else if(idx==2)quit_desktop=1;
      else if(idx==3)info_dialog("Trash",
        "Drag files here to delete them.");
      else if(idx>=10&&wins[idx-10].used){
        int pa=active_win;wins[idx-10].min=0;
        bring_front(idx-10);open_window_paint(idx-10,pa);
        redraw_rect(0,SH-70,SW,70);
      }
    } else info_dialog("Properties",
      idx==0?"Drive A: floppy disk.":
      idx==1?"Drive C: hard disk.":
      idx==2?"Exit to the AMDos prompt.":
      idx==3?"Trash. Drag files here to delete.":
      "Minimised window. Open to restore.");
  }
}
/* Right-click / F9 targeting at a point. */
static void ctx_open_at(int x,int y){
  int wi;
  if(ctx_kind)ctx_close();
  if(open_menu>=0){menu_erase();open_menu=-1;
    redraw_rect(56,0,440,MENUBAR_H);}
  if(y<MENUBAR_H){ctx_open(1,x,MENUBAR_H,-1,-1);return;}
  wi=win_at(x,y);
  if(wi>=0){
    struct Win*w=&wins[wi];
    int pa=active_win;bring_front(wi);
    if(pa>=0&&pa!=wi){redraw_title(pa);redraw_title(wi);}
    if(y<w->y+18){ctx_open(3,x,y,wi,-1);return;}
    if(w->type==0){
      int idx=item_at(wi,x,y);
      if(idx>=0){
        if(idx!=w->sel){w->sel=idx;redraw_content(wi);}
        ctx_open(2,x,y,wi,idx);return;
      }
      ctx_open(1,x,y,-1,-1);return;
    }
    if(w->type==2||w->type==3){
      int cx=w->x+2,cy=win_content_y(w),cw=w->w-4;
      int cols=cw/ICON_CELL_W;if(cols<1)cols=1;
      {int col=(x-cx-8)/ICON_CELL_W,row=(y-cy-8)/ICON_CELL_H;
       int idx=row*cols+col,maxidx=(w->type==2)?3:0,i;
       if(w->type==3)for(i=0;group_items[w->acc][i].label;i++)maxidx++;
       if(col>=0&&col<cols&&row>=0&&idx>=0&&idx<maxidx){
         if(idx!=w->sel){w->sel=idx;redraw_content(wi);}
         ctx_open(4,x,y,wi,idx);return;
       }}
      ctx_open(3,x,y,wi,-1);return;
    }
    ctx_open(3,x,y,wi,-1);return;
  }
  if(y>=SH-68&&y<SH-8){
    int i,slot=0;
    if(x>=8&&x<56){ctx_open(5,x,y-76,-1,0);return;}
    if(x>=88&&x<136){ctx_open(5,x,y-76,-1,1);return;}
    if(x>=190&&x<238){ctx_open(5,x,y-76,-1,2);return;}
    if(x>=SW-56&&x<SW-8){ctx_open(5,x,y-76,-1,3);return;}
    for(i=0;i<MAXWIN;i++)if(wins[i].used&&wins[i].min){
      int ix=256+slot*80;
      if(x>=ix&&x<ix+76){ctx_open(5,x,y-76,-1,10+i);return;}
      slot++;
    }
  }
  ctx_open(1,x,y,-1,-1);
}
static void desk_select(int n){
  int old=desk_sel;desk_sel=n;
  if(old>=0&&old!=n)
    redraw_rect(old==0?4:old==1?84:old==2?186:SW-60,SH-70,56,70);
  redraw_rect(n==0?4:n==1?84:n==2?186:SW-60,SH-70,56,70);
}
static void handle_click(int x,int y,int dbl){
  int wi;
  /* context menu: click item or click away to dismiss */
  if(ctx_kind){
    if(x>=ctx_x&&x<ctx_x+CTX_W&&y>=ctx_y&&y<ctx_y+ctx_h()){
      int idx=(y-ctx_y-2)/18;
      if(idx>=0&&idx<ctx_n){ctx_action(idx);return;}
    }
    ctx_close();
    return;
  }
  /* top menu bar */
  if(y<MENUBAR_H){
    int i;
    for(i=0;i<4;i++){
      int mx0=menu_x[i]+52;
      if(x>=mx0&&x<mx0+text_w(menu_names[i])+8){
        {int old=open_menu,ox=menu_ax,oy=menu_ay;
         open_menu=(open_menu==i)?-1:i;
         if(old>=0)redraw_rect(ox,oy,menu_width(old)+4,menu_height(old)+4);
         menu_ax=mx0-4;menu_ay=MENUBAR_H;
         redraw_rect(56,0,440,MENUBAR_H);
         if(open_menu>=0){snd_click();
           cursor_hide();
           clip_x0=menu_ax;clip_y0=menu_ay;
           clip_x1=menu_ax+menu_width(open_menu)+4;
           clip_y1=menu_ay+menu_height(open_menu)+4;
           draw_menu(open_menu);
           clip_x0=0;clip_y0=0;clip_x1=SW;clip_y1=SH;
           cursor_show();}
         return;}
      }
    }
    if(open_menu>=0){int old=open_menu;open_menu=-1;
      redraw_rect(menu_ax,menu_ay,menu_width(old)+4,menu_height(old)+4);
      redraw_rect(56,0,440,MENUBAR_H);}
    return;
  }
  if(open_menu>=0){
    int m=open_menu;
    int mx0=menu_ax,my0=menu_ay;
    int w=menu_width(m),h=menu_height(m);
    open_menu=-1;
    if(x>=mx0&&x<mx0+w&&y>=my0&&y<my0+h){
      int idx=(y-my0-2)/18;
      if(idx>=0&&menus[m][idx].label){
        redraw_rect(mx0,my0,menu_width(m)+4,menu_height(m)+4);
        if(my0<=MENUBAR_H)redraw_rect(56,0,440,MENUBAR_H);
        snd_menu();
        menu_action(menus[m][idx].id);
        return;
      }
    }
    redraw_rect(mx0,my0,menu_width(m)+4,menu_height(m)+4);
    if(my0<=MENUBAR_H)redraw_rect(56,0,440,MENUBAR_H);
    return;
  }
  wi=win_at(x,y);
  if(wi<0){
    /* desktop icons along the bottom */
    if(y>=SH-68&&y<SH-8){
      int i,slot=0;
      if(x>=8&&x<56){
        if(dbl){desk_sel=0;open_folder("A:\\");}
        else if(desk_sel!=0)desk_select(0);
        return;}
      if(x>=88&&x<136){
        if(dbl){desk_sel=1;open_folder("C:\\");}
        else if(desk_sel!=1)desk_select(1);
        return;}
      if(x>=190&&x<238){
        if(dbl)quit_desktop=1;
        else if(desk_sel!=2)desk_select(2);
        return;
      }
      if(x>=SW-56&&x<SW-8){
        if(dbl)info_dialog("Trash","Drag files here to delete them.\n"
          "Deleted files are removed\nimmediately after confirmation.");
        else if(desk_sel!=3)desk_select(3);
        return;
      }
      for(i=0;i<MAXWIN;i++)if(wins[i].used&&wins[i].min){
        int ix=256+slot*80;
        if(x>=ix&&x<ix+76){
          if(dbl){int pa=active_win;wins[i].min=0;bring_front(i);
                  open_window_paint(i,pa);redraw_rect(0,SH-70,SW,70);}
          return;
        }
        slot++;
      }
    }
    {int pa=active_win;active_win=-1;
     if(desk_sel>=0){int old=desk_sel;desk_sel=-1;
       redraw_rect(old==0?4:old==1?84:old==2?186:SW-60,SH-70,56,70);}
     if(pa>=0)redraw_title(pa);
     return;}
  }
  {int pa=active_win;
   bring_front(wi);
   if(pa>=0&&pa!=wi){redraw_title(pa);redraw_title(wi);}
  }
  {struct Win*w=&wins[wi];
   /* system-menu box: click = menu, double-click = close */
   if(x>=w->x+3&&x<w->x+21&&y>=w->y+3&&y<w->y+18){
     if(dbl){close_window(wi);return;}
     ctx_open(3,w->x,w->y+18,wi,-1);return;
   }
   if(x>=w->x+w->w-39&&x<w->x+w->w-21&&y>=w->y+3&&y<w->y+18){
     minimise_window(wi);return;
   }
   if(x>=w->x+w->w-21&&x<w->x+w->w-3&&y>=w->y+3&&y<w->y+18){
     maximise_toggle(wi);return;
   }
   if(y<w->y+18){return;} /* title: drag handled in loop */
   if(win_has_menu(w)&&y<w->y+36){
     int i=(x-w->x-10)/64;
     int n=(w->type==2)?4:3;
     if(i>=0&&i<n){
       if(w->type==2&&i==3){
         info_dialog("AMDesk Help",
           "Mouse or arrow keys + Enter.\n"
           "Double-click opens groups,\n"
           "programs and files.\n"
           "F10 menus, Esc closes,\n"
           "Right-click/F9 context menu,\n"
           "Tab switches window,\n"
           "Ctrl+Q exits to AMDos.");
         return;
       }
       open_menu=(w->type==2)?(i==0?1:i==1?3:0):(i+1);
       menu_ax=w->x+6+i*64;menu_ay=w->y+36;
       menu_sel=0;
       cursor_hide();
       clip_x0=menu_ax;clip_y0=menu_ay;
       clip_x1=menu_ax+menu_width(open_menu)+4;
       clip_y1=menu_ay+menu_height(open_menu)+4;
       draw_menu(open_menu);
       clip_x0=0;clip_y0=0;clip_x1=SW;clip_y1=SH;
       cursor_show();
     }
     return;
   }
   if(w->type==0){
     int sx=w->x+w->w-16,sy=win_content_y(w),sh=w->y+w->h-20-sy;
     if(x>=sx&&x<sx+14&&y>=sy&&y<sy+sh){
       if(y<sy+16){if(w->scroll>0)w->scroll--;}
       else if(y>sy+sh-17){w->scroll++;}
       else {
         int cw=w->w-18,ch=w->y+w->h-20-sy;
         int visible=(view_mode==0)?((cw/ICON_CELL_W)*(ch/ICON_CELL_H)):((ch-16)/16);
         int maxscroll=w->count-visible;
         if(maxscroll>0)
           w->scroll=((y-sy-17)*maxscroll)/(sh-34);
         if(w->scroll<0)w->scroll=0;
         if(w->scroll>maxscroll)w->scroll=maxscroll;
       }
       redraw_content(wi);return;
     }
     {int idx=item_at(wi,x,y);
      if(idx!=w->sel){w->sel=idx;redraw_content(wi);}
      if(dbl&&idx>=0)open_item(wi,idx);
      return;
     }
   } else if(w->type==1) {
     accessory_click(wi,x,y);
   } else {
     int cx,cy,cw,cols,col,row,idx,maxidx;
     cx=w->x+2;cy=win_content_y(w);cw=w->w-4;
     cols=cw/ICON_CELL_W;if(cols<1)cols=1;
     col=(x-cx-8)/ICON_CELL_W;row=(y-cy-8)/ICON_CELL_H;
     idx=row*cols+col;
     maxidx=(w->type==2)?3:0;
     if(w->type==3){int i;for(i=0;group_items[w->acc][i].label;i++)maxidx++;}
     if(col<0||col>=cols||row<0||idx<0||idx>=maxidx){return;}
     if(idx!=w->sel){w->sel=idx;redraw_content(wi);}
     if(dbl)group_item_open(wi,idx);
     return;
   }
  }
}
static long tick_count2(void){
  return *(long __far*)0x0040006cUL;
}
/* Graphical boot splash while the desktop loads. Any key or
   click skips it. Text checkpoints before graphics mode are
   unaffected, and Shift-skip happens in AMDos before this
   program starts, so a graphics failure still leaves the
   text trail Steve can report. */
static void splash(void){
  long start;
  snd_chime();
  set_col(TH.desk_txt,TH.desk);
  fill_rect(0,0,SW,SH,0);
  bevel_rect(6,6,SW-12,SH-12,1);
  draw_logo(SW/2,SH/2-(SH<300?36:64),SH>=300);
  set_col(TH.desk_txt,TH.desk);
  draw_text_big(SW/2,SH/2+(SH<300?6:8),"AMDesk",SH>=300?3:2);
  draw_text_center(SW/2,SH/2+(SH<300?40:58),
    "Built for Amstrad Systems",1,0);
  draw_text_center(SW/2,SH-44,
    "AMDesk 1.0 by Steve O'Doherty - Retro Systems Ireland (C) 2026",1,0);
  draw_text_center(SW/2,SH-26,"Loading... (press a key to skip)",1,0);
  start=tick_count2();
  while(tick_count2()-start<18){        /* about 1 second */
    sound_poll();
    if(key_ready()){getkey();break;}
    mouse_poll();
    if(mbtn&1)break;
  }
}
/* Text boot menu after the AMDos banner (AUTOEXEC launches
   this program). Returns 1 for AMDos prompt, 0 for desktop.
   BOOT=DESK/DOS and BOOTTIME= in AMDESK.INI configure the
   default and countdown; AMDESK /Q skips the menu. Holding
   Shift at boot still skips AUTOEXEC entirely in AMDos. */
static int boot_menu(void){
  long start,last=-1;
  int paused=0;
  if(boot_time==0)return boot_default_dos;
  puts_("\nAMDesk 1.0 by Steve O'Doherty - Retro Systems Ireland (C) 2026\n");
  puts_("  1. Boot to AMDesk\n");
  puts_("  2. Boot to AMDos\n");
  start=tick_count2();
  for(;;){
    long elapsed=(tick_count2()-start)/18;
    int remain=boot_time-(int)elapsed;
    if(!paused&&remain!=last){
      last=remain;
      printf_("\rDefault: %s in %d second%s. 1/Enter=AMDesk, 2/Esc=AMDos   ",
        boot_default_dos?"AMDos":"AMDesk",remain,remain==1?"":"s");
    }
    if(!paused&&remain<=0){putc_('\n');return boot_default_dos;}
    if(key_ready()){
      int k=getkey();int a=k&0xff;
      if(a=='1'||a==13){putc_('\n');return 0;}
      if(a=='2'||a==27){putc_('\n');return 1;}
      if(!paused){
        paused=1;
        puts_("\rCountdown paused. Press 1/Enter for AMDesk, 2/Esc for AMDos.   \n");
      }
    }
  }
}
int main(void){
  int i;
  long last_click_tick=0;int last_click_x=0,last_click_y=0;
  long last_clock=0;
  int drag_win=-1,drag_off_x=0,drag_off_y=0;
  int resize_win=-1;
  int drag_item_win=-1,drag_item_idx=-1,dragging_item=0;
  int outline_shown=0,outline_x=0,outline_y=0,outline_w=0,outline_h=0;
  int item_outline_shown=0,item_outline_x=0,item_outline_y=0;
  int last_minute=-1;
  shrink_self(0x1100); /* PSP+64K segment: fits 512K PC1512 */
  {char*tail=cmdtail(); int safe_kbd=0,debug=0;
   for(i=0;tail[i];i++){
     if(tail[i]=='K'||tail[i]=='k')safe_kbd=1;
     if(tail[i]=='D'||tail[i]=='d')debug=1;
   }
   for(i=0;i<MAXWIN;i++){wins[i].used=0;zorder[i]=i;}
   load_settings();
   {int skip_menu=debug;
    for(i=0;tail[i];i++)if(tail[i]=='Q'||tail[i]=='q')skip_menu=1;
    if(!skip_menu&&boot_menu()){
      puts_("AMDos prompt. Type AMDESK /Q for the desktop.\n");
      return 0;
    }
   }
   puts_("AMDesk desktop 1.0 starting...\n");
   puts_("Stage 1: settings\n"); if(debug)getkey();
   for(i=0;tail[i];i++){
     if(tail[i]=='H'||tail[i]=='h')gfx_force=1;
     if(tail[i]=='E'||tail[i]=='e')gfx_force=2;
     if(tail[i]=='C'||tail[i]=='c')gfx_force=3;
   }
   puts_(gfx_force==1?"Stage 2: graphics Hercules 720x348\n":
         gfx_force==2?"Stage 2: graphics EGA colour 640x350\n":
         gfx_force==3?"Stage 2: graphics CGA mode 6 640x200\n":
         "Stage 2: graphics auto (Hercules/EGA/CGA)\n");
   if(debug)getkey();
   gfx_init();
   mx=SW/2;my=SH/2;
   if(!safe_kbd)mouse_init(); else mouse_kind=0;
   splash();
   /* Build the scene without painting: one draw total,
      not one per window opened. */
   defer_redraw=1;
   open_folder("C:\\");
   open_progman();
  }
  /* if C: empty/unavailable, open A: instead */
  {int i;for(i=0;i<MAXWIN;i++)
    if(wins[i].used&&wins[i].type==0&&wins[i].count==0){
      wins[i].used=0;
      open_folder("A:\\");
      open_progman();
      break;
    }}
  defer_redraw=0;
  mx=SW/2;my=SH/2;
  redraw_all();
  while(!quit_desktop){
    int prev_mx=mx,prev_my=my;
    sound_poll();
    mouse_poll();
    /* menu hover */
    if(open_menu>=0&&my<MENUBAR_H){
      for(i=0;i<4;i++){
        int mx0=menu_x[i]+52;
        if(mx>=mx0&&mx<mx0+text_w(menu_names[i])+8&&open_menu!=i){
          menu_switch(i,mx0-4,MENUBAR_H);
        }
      }
    }
    if((mbtn&1)&&!(mbtn_prev&1)){
      long now=tick_count();
      int dbl=(now-last_click_tick<10&&
               mx-last_click_x<6&&last_click_x-mx<6&&
               my-last_click_y<6&&last_click_y-my<6);
      last_click_tick=now;last_click_x=mx;last_click_y=my;
      /* start drags */
      {int wi=win_at(mx,my);
       if(wi>=0&&open_menu<0){
         struct Win*w=&wins[wi];
         if(my>=w->y&&my<w->y+18&&mx>w->x+21&&mx<w->x+w->w-42){
           drag_win=wi;drag_off_x=mx-w->x;drag_off_y=my-w->y;outline_w=0;outline_shown=0;
           bring_front(wi);
         } else if(mx>=w->x+w->w-14&&my>=w->y+w->h-14){
           resize_win=wi;bring_front(wi);outline_w=0;outline_shown=0;
         } else if(w->type==0){
           int idx=item_at(wi,mx,my);
           if(idx>=0){drag_item_win=wi;drag_item_idx=idx;dragging_item=0;}
         }
       }
      }
      handle_click(mx,my,dbl);
    }
    if((mbtn&1)&&(drag_win>=0||resize_win>=0||drag_item_win>=0)){
      if((drag_win>=0||resize_win>=0)&&(mx!=prev_mx||my!=prev_my)){
        int wi=drag_win>=0?drag_win:resize_win;
        struct Win*w=&wins[wi];
        cursor_hide();
        if(outline_shown)xor_rect(outline_x,outline_y,outline_w,outline_h);
        if(drag_win>=0){
          outline_x=mx-drag_off_x;outline_y=my-drag_off_y;
          outline_w=w->w;outline_h=w->h;
          if(outline_y<MENUBAR_H)outline_y=MENUBAR_H;
          if(outline_x<0)outline_x=0;
          if(outline_x>SW-60)outline_x=SW-60;
          if(outline_y>SH-30)outline_y=SH-30;
        }else{
          outline_x=w->x;outline_y=w->y;
          outline_w=mx-w->x+8;outline_h=my-w->y+8;
          if(outline_w<180)outline_w=180;
          if(outline_h<110)outline_h=110;
          if(outline_x+outline_w>SW)outline_w=SW-outline_x;
          if(outline_y+outline_h>SH)outline_h=SH-outline_y;
        }
        xor_rect(outline_x,outline_y,outline_w,outline_h);
        outline_shown=1;
        cursor_show();
      }
      if(drag_item_win>=0&&(mx-last_click_x>8||last_click_x-mx>8||
                             my-last_click_y>8||last_click_y-my>8)){
        dragging_item=1;
        if(mx!=prev_mx||my!=prev_my){
          cursor_hide();
          if(item_outline_shown)
            xor_rect(item_outline_x,item_outline_y,48,28);
          item_outline_x=mx-24;item_outline_y=my-8;
          xor_rect(item_outline_x,item_outline_y,48,28);
          item_outline_shown=1;
          cursor_show();
        }
      }
    }
    if(!(mbtn&1)&&(mbtn_prev&1)){
      if(drag_win>=0||resize_win>=0){
        int wi=drag_win>=0?drag_win:resize_win;
        struct Win*w=&wins[wi];
        int ox=w->x,oy=w->y,ow=w->w,oh=w->h;
        cursor_hide();
        if(outline_shown)xor_rect(outline_x,outline_y,outline_w,outline_h);
        outline_shown=0;
        if(outline_w>0){
          w->x=outline_x;w->y=outline_y;w->w=outline_w;w->h=outline_h;
        }
        drag_win=-1;resize_win=-1;outline_w=0;
        /* exposed strips of the old bounds only (old minus
           new), then the window itself painted directly -
           never the union, never the background under it */
        if(oy<w->y)redraw_rect(ox,oy,ow+5,w->y-oy);
        if(oy+oh>w->y+w->h)
          redraw_rect(ox,w->y+w->h,ow+5,oy+oh-(w->y+w->h)+5);
        if(ox<w->x)redraw_rect(ox,oy,w->x-ox,oh+5);
        if(ox+ow>w->x+w->w)
          redraw_rect(w->x+w->w,oy,ox+ow-(w->x+w->w)+5,oh+5);
        draw_win_direct(wi);
      }
      if(item_outline_shown){
        cursor_hide();
        xor_rect(item_outline_x,item_outline_y,48,28);
        item_outline_shown=0;cursor_show();
      }
      if(drag_item_win>=0&&dragging_item){
        int src_win=drag_item_win,idx=drag_item_idx;
        struct Item*it=&items[src_win][idx];
        char src[96];
        join_path(src,wins[src_win].path,it->name);
        if(mx>=SW-56&&mx<SW-8&&my>=SH-68&&my<SH-8){
          char buf[128];
          scopy(buf,"Delete ");scat(buf,it->name);scat(buf,"?");
          if(dialog("Trash",buf,1,NULL,0)){
            delete_recursive(src,it->attr&0x10);
          }
          refresh_all_folders();
        } else {
          int target=win_at(mx,my);
          if(target>=0&&target!=src_win&&wins[target].type==0){
            char dst[96];
            join_path(dst,wins[target].path,it->name);
            if(copy_recursive(src,dst,it->attr&0x10))
              info_dialog("Copy","Copy failed.");
            refresh_all_folders();
          }
        }
      }
      drag_item_win=-1;dragging_item=0;
    }
    if((mbtn&2)&&!(mbtn_prev&2)){
      ctx_open_at(mx,my); /* Amstrad right button */
    }
    if(ctx_kind&&mx>=ctx_x&&mx<ctx_x+CTX_W&&
       my>=ctx_y&&my<ctx_y+ctx_h()){
      int idx=(my-ctx_y-2)/18;
      if(idx>=0&&idx<ctx_n&&idx!=ctx_sel){
        int old=ctx_sel;ctx_sel=idx;
        ctx_draw_row(old);ctx_draw_row(idx);
      }
    }
    cursor_update();
    /* clock refresh once a second if clock/menubar visible */
    {long now=tick_count();
     if(now-last_clock>=18){
       int yy,mo,dd,hh,mi,ss;
       last_clock=now;
       dos_datetime(&yy,&mo,&dd,&hh,&mi,&ss);
       if(mi!=last_minute){
         last_minute=mi;
         redraw_rect(SW-56,0,56,MENUBAR_H);
       }
       for(i=0;i<MAXWIN;i++)
         if(wins[i].used&&!wins[i].min&&wins[i].type==1&&wins[i].acc==1)
           redraw_content(i);
     }
    }
    if(key_ready()){
      int k=getkey();int scan=k>>8;int a=k&0xff;
      if(a==0||a==0xe0){
        int step=8;
        switch(scan){
          case 0x4b:
            if(ctx_kind){int old=ctx_sel;
              ctx_sel=(ctx_sel+ctx_n-1)%ctx_n;
              ctx_draw_row(old);ctx_draw_row(ctx_sel);}
            else if(open_menu>=0){int m=(open_menu+3)%4;
              menu_switch(m,menu_x[m]+48,MENUBAR_H);}
            else mx-=step;
            break;
          case 0x4d:
            if(ctx_kind){int old=ctx_sel;
              ctx_sel=(ctx_sel+1)%ctx_n;
              ctx_draw_row(old);ctx_draw_row(ctx_sel);}
            else if(open_menu>=0){int m=(open_menu+1)%4;
              menu_switch(m,menu_x[m]+48,MENUBAR_H);}
            else mx+=step;
            break;
          case 0x48:
            if(ctx_kind){int old=ctx_sel;
              ctx_sel=(ctx_sel+ctx_n-1)%ctx_n;
              ctx_draw_row(old);ctx_draw_row(ctx_sel);}
            else if(open_menu>=0){
              do{menu_sel=(menu_sel+15)%16;}
              while(menus[open_menu][menu_sel].id!=-1&&
                    !menus[open_menu][menu_sel].label);
              if(menus[open_menu][menu_sel].id==-1)menu_sel=0;
              menu_paint();
            } else my-=step;
            break;
          case 0x50:
            if(ctx_kind){int old=ctx_sel;
              ctx_sel=(ctx_sel+1)%ctx_n;
              ctx_draw_row(old);ctx_draw_row(ctx_sel);}
            else if(open_menu>=0){
              do{menu_sel=(menu_sel+1)%16;}
              while(menus[open_menu][menu_sel].id!=-1&&
                    !menus[open_menu][menu_sel].label);
              if(menus[open_menu][menu_sel].id==-1)menu_sel=0;
              menu_paint();
            } else my+=step;
            break;
          case 0x44: /* F10 (Shift+F10 = context menu) */
            if(peekb(0x40,0x17)&3){ctx_open_at(mx,my);break;}
            if(open_menu>=0){menu_erase();open_menu=-1;
              redraw_rect(56,0,440,MENUBAR_H);}
            else{snd_click();menu_switch(0,menu_x[0]+48,MENUBAR_H);}
            break;
          case 0x43: /* F9: context menu at cursor */
            ctx_open_at(mx,my);break;
          case 0x3b: /* F1 help */
            info_dialog("AMDesk Help",
              "Mouse or arrow keys + Enter.\n"
              "Double-click opens files.\n"
              "Drag files between windows\n"
              "to copy, to Trash to delete.\n"
              "F10 menus, Esc closes,\n"
              "Right-click/F9 context menu,\n"
              "Tab switches window.");
            break;
        }
        if(mx<0)mx=0;if(mx>=SW)mx=SW-1;
        if(my<0)my=0;if(my>=SH)my=SH-1;
        cursor_update();
      } else if(a==13&&ctx_kind){
        ctx_action(ctx_sel);
      } else if(a==13&&open_menu>=0){
        int id=menus[open_menu][menu_sel].id;
        menu_erase();open_menu=-1;
        redraw_rect(56,0,440,MENUBAR_H);snd_menu();
        if(id>=0)menu_action(id);
      } else if(a==13){
        long now=tick_count();
        int dbl=(now-last_click_tick<10&&mx==last_click_x&&my==last_click_y);
        last_click_tick=now;last_click_x=mx;last_click_y=my;
        handle_click(mx,my,dbl);
      } else if(a==27){
        if(ctx_kind)ctx_close();
        else if(open_menu>=0){menu_erase();open_menu=-1;
          redraw_rect(56,0,440,MENUBAR_H);}
        else if(active_win>=0)close_window(active_win);
      } else if(a==9){
        int start=active_win;
        for(i=1;i<=MAXWIN;i++){
          int wi=zorder[(MAXWIN-i+MAXWIN)%MAXWIN];
          if(wins[wi].used&&wi!=active_win){
            bring_front(wi);
            if(start>=0)redraw_title(start);
            redraw_title(wi);
            break;
          }
        }
      } else if(a==17){ /* Ctrl+Q */
        quit_desktop=1;
      } else if(active_win>=0&&wins[active_win].type==1&&
                wins[active_win].acc==0){
        calc_key(&wins[active_win],(char)a);
        redraw_content(active_win);
      } else if(active_win>=0&&wins[active_win].type==1&&
                wins[active_win].acc==3){
        if(a==19){ /* Ctrl+S */
          if(notepad_file[0]){
            int h=dos_create(notepad_file);
            if(h>=0){dos_write(h,notepad_text,notepad_len);dos_close(h);}
          }
        } else if(a==8){
          if(notepad_len>0)notepad_text[--notepad_len]=0;
        } else if(a==13){
          if(notepad_len<720){notepad_text[notepad_len++]='\n';
            notepad_text[notepad_len]=0;}
        } else if(a>=32&&notepad_len<720){
          notepad_text[notepad_len++]=(char)a;
          notepad_text[notepad_len]=0;
        }
        redraw_content(active_win);
      }
    }
  }
  cursor_hide();
  amstrad_mouse_remove();
  gfx_text();
  cls_();
  puts_("AMDesk desktop closed. Type AMDESK to return.\n");
  return 0;
}
