#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# AMDesk OS reproducible build. Run: python3 build/build.py
import os, re, struct, subprocess, sys, hashlib, zipfile, shutil
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC=os.path.join(ROOT,'src')
OUT=os.path.join(ROOT,'dist')
sys.path.insert(0,os.path.join(ROOT,'build'))
from mkfat import FatImage
WATCOM=os.path.join(ROOT,'tools','ow')
ENV=dict(os.environ)
ENV['WATCOM']=WATCOM
ENV['PATH']=os.path.join(WATCOM,'binl64')+':'+ENV['PATH']
def run(cmd,cwd=SRC):
    print('+',' '.join(cmd))
    r=subprocess.run(cmd,cwd=cwd,env=ENV,capture_output=True,text=True)
    out=r.stdout+r.stderr
    for line in out.splitlines():
        if 'Error' in line or 'error' in line.lower() and '0 errors' not in line:
            print(line)
    if r.returncode!=0:
        print(out)
        raise SystemExit('command failed: '+' '.join(cmd))
    return out
def nasm_bin(src,out,defs=()):
    run(['nasm','-f','bin']+list(defs)+['-o',out,src])
def nasm_obj(src,out,defs=()):
    run(['nasm','-f','obj']+list(defs)+['-o',out,src])
def wcc(src,out,defs=()):
    run(['wcc','-0','-ms','-s','-os','-zl','-zls','-ecc']+
        ['-D'+d for d in defs]+['-fo='+out,src])
def wlink_raw(name,objs,offset=None):
    cmd=['wlink','format','raw','bin','name',name,'file',','.join(objs),
         'option','map='+name.rsplit('.',1)[0]+'.map']
    if offset is not None:
        cmd[-1]+=f',offset={offset}'
    run(cmd)
def padded(binfile,mapfile,base=0):
    t=open(os.path.join(SRC,mapfile)).read()
    m=re.search(r'_BSS\s+BSS\s+DGROUP\s+([0-9a-f]+)\s+([0-9a-f]+)',t)
    end=int(m.group(1),16)+int(m.group(2),16)-base
    data=bytearray(open(os.path.join(SRC,binfile),'rb').read())
    if end>len(data):
        data+=b'\x00'*(end-len(data))
    if end>0x10000:
        raise SystemExit(f'{binfile} exceeds 64K segment: {end}')
    return bytes(data)
def gen_bootsectors():
    def arr(name,fn):
        data=open(os.path.join(SRC,fn),'rb').read()
        out=[f"static const u8 {name}[{len(data)}]={{"] 
        for i in range(0,len(data),16):
            out.append(','.join(str(b) for b in data[i:i+16])+',')
        out.append('};')
        return '\n'.join(out)
    open(os.path.join(SRC,'bootsectors.h'),'w').write(
        "/* Generated from boot.asm/mbr.asm - GPL-3.0-only */\n"+
        arr('boot12_code','boot12.bin')+'\n'+
        arr('boot16_code','boot16.bin')+'\n'+
        arr('mbr_code','mbr.bin')+'\n'+
        arr('nonsys_code','boot_nonsys.bin')+'\n')
def build_all():
    os.makedirs(OUT,exist_ok=True)
    nasm_bin('boot.asm','boot12.bin')
    nasm_bin('boot.asm','boot16.bin',['-DFAT16'])
    nasm_bin('mbr.asm','mbr.bin')
    nasm_bin('boot_nonsys.asm','boot_nonsys.bin')
    gen_bootsectors()
    nasm_obj('entry.asm','entry.obj')
    nasm_obj('crt0.asm','crt0.obj')
    nasm_obj('crt0.asm','crt0_exe_ints.obj',['-DEXE'])
    nasm_obj('crt0_exe.asm','crt0_exe.obj')
    nasm_obj('mouse.asm','mouse.obj')
    wcc('kernel.c','kernel.obj')
    wlink_raw('amdesk.sys',['entry.obj','kernel.obj'])
    wcc('lib.c','lib.obj')
    progs={}
    def com(name,src,extra_objs=(),defs=()):
        obj=name.lower().replace('.com','.obj')
        wcc(src,obj,defs)
        wlink_raw(name.lower(),['crt0.obj',obj]+list(extra_objs)+['lib.obj'],'0x100')
        progs[name]=padded(name.lower(),name.lower().replace('.com','.map'),0x100)
    com('AMDESK.COM','desktop.c',['mouse.obj'])
    com('EDIT.COM','edit.c')
    com('SETUP.COM','setup.c',['mouse.obj'])
    com('COMPLETE.COM','complete.c')
    com('MODETST.COM','modetest.c')
    com('BOOTFIX.COM','bootfix.c')
    com('HELLO.COM','hello.c')
    # BEEP standalone (no lib) so it fits Setup Disk 2
    wcc('beep.c','beep.obj')
    wlink_raw('beep.com',['crt0.obj','beep.obj'],'0x100')
    progs['BEEP.COM']=padded('beep.com','beep.map',0x100)
    for name in ['MEM','CHKDSK','ATTRIB','TREE','FIND','SORT','FC','MORE',
                 'LABEL','SYS','FORMAT','FDISK','COMMAND']:
        com(name+'.COM','utils.c',defs=['PROG_'+name])
    # HELLO.EXE
    run(['wlink','format','dos','name','hello.exe','file',
         'crt0_exe.obj,hello.obj,lib.obj,crt0_exe_ints.obj',
         'option','map=hello_exe.map,stack=2048'])
    progs['HELLO.EXE']=open(os.path.join(SRC,'hello.exe'),'rb').read()
    kernel=padded('amdesk.sys','kernel.map')
    print('kernel bytes',len(kernel))
    for k,v in sorted(progs.items()):
        print(k,len(v))
    return kernel,progs
def read_doc(name):
    p=os.path.join(ROOT,'docs',name)
    return open(p,'rb').read() if os.path.exists(p) else b''
def make_images(kernel,progs):
    boot12=open(os.path.join(SRC,'boot12.bin'),'rb').read()
    boot16=open(os.path.join(SRC,'boot16.bin'),'rb').read()
    mbr=open(os.path.join(SRC,'mbr.bin'),'rb').read()
    nonsys=open(os.path.join(SRC,'boot_nonsys.bin'),'rb').read()
    readme=read_doc('README.TXT');manual=read_doc('MANUAL.TXT')
    licence=read_doc('LICENSE.TXT')
    # 720K setup disk
    img=FatImage(1440,2,112,0xf9,boot12,'AMDESK OS',serial=0x20261272)
    img.add_file('AMDESK.SYS',kernel,0x07)
    img.add_file('CONFIG.SYS',b'FILES=20\r\nBUFFERS=10\r\n')
    img.add_file('AUTOEXEC.BAT',b'@ECHO OFF\r\nPATH A:\\\r\nSETUP\r\n')
    for name,data in progs.items():
        img.add_file(name,data)
    img.add_file('README.TXT',readme)
    img.add_file('MANUAL.TXT',manual)  # BOOTFIX stays Disk-1-only: Disk 2 space
    img.add_file('LICENSE.TXT',licence)
    img.add_file('AMDESK.INI',
        b'; AMDesk settings - hand-editable\r\nPATTERN=2\r\n'
        b'MOUSE_SPEED=2\r\nVIEW=ICONS\r\nSORT=NAME\r\nDISPLAY=AUTO\r\nTHEME=TEAL\r\nBOOT=DESK\r\nBOOTTIME=30\r\n')
    img.add_file('DISK2.TAG',b'AMDesk 1.0 Setup Disk 2 (720K full disk)\r\n')
    setup=img.finalize()
    open(os.path.join(OUT,'amdesk-setup-720k.img'),'wb').write(setup)
    # 360K disks: disk1 boot+desktop+setup+essentials, disk2 utils+docs
    img=FatImage(720,2,112,0xfd,boot12,'AMDESK OS1',spt=9,heads=2,serial=0x20261201)
    img.add_file('AMDESK.SYS',kernel,0x07)
    img.add_file('CONFIG.SYS',b'FILES=20\r\nBUFFERS=10\r\n')
    img.add_file('AUTOEXEC.BAT',b'@ECHO OFF\r\nPATH A:\\\r\nSETUP\r\n')
    for name in ['AMDESK.COM','SETUP.COM','COMMAND.COM','EDIT.COM',
                 'FORMAT.COM','FDISK.COM','HELLO.COM','BOOTFIX.COM',
                 'MODETST.COM']:
        img.add_file(name,progs[name])
    img.add_file('README.TXT',readme)
    open(os.path.join(OUT,'amdesk-setup-360k-disk1.img'),'wb').write(img.finalize())
    img=FatImage(720,2,112,0xfd,nonsys,'AMDESK OS2',spt=9,heads=2,serial=0x20261202)
    # Disk 2 carries only what Disk 1 lacks, plus the kernel/desktop
    # so COMPLETE can update a 1.0 install. (All programs + docs +
    # kernel overflow a 360K image; mkfat now asserts on overflow.)
    img.add_file('AMDESK.SYS',kernel,0x07)
    for name in ['AMDESK.COM','COMPLETE.COM','MODETST.COM','CHKDSK.COM',
                 'ATTRIB.COM','TREE.COM','FIND.COM','SORT.COM','FC.COM',
                 'MORE.COM','MEM.COM','SYS.COM','LABEL.COM','HELLO.EXE',
                 'BEEP.COM']:  # SETUP.COM Disk-1/720K only (Disk 2 space)
        img.add_file(name,progs[name])
    img.add_file('README.TXT',readme)
    img.add_file('MANUAL.TXT',manual)  # BOOTFIX stays Disk-1-only: Disk 2 space
    img.add_file('LICENSE.TXT',licence)
    img.add_file('DISK2.TAG',b'AMDesk 1.0 Setup Disk 2\r\n'
                 b'Run A:\\COMPLETE to finish an existing install.\r\n')
    open(os.path.join(OUT,'amdesk-setup-360k-disk2.img'),'wb').write(img.finalize())
    # preinstalled 30MB HD: MBR + partition at 63, FAT16
    total=61440;part_lba=63;part_secs=total-part_lba
    hd=bytearray(total*512)
    m=bytearray(mbr)
    m[446]=0x80;m[447]=1;m[448]=1;m[449]=0  # CHS 0,1,1 = LBA63 @63spt
    m[450]=0x06
    m[451]=0xfe;m[452]=0xff;m[453]=0xff
    struct.pack_into('<I',m,454,part_lba)
    struct.pack_into('<I',m,458,part_secs)
    m[510]=0x55;m[511]=0xaa
    hd[0:512]=m
    vol=FatImage(part_secs,2,512,0xf8,boot16,'AMDESK OS',
                 spt=63,heads=16,hidden=part_lba)
    vol.add_file('AMDESK.SYS',kernel,0x07)
    vol.add_file('CONFIG.SYS',
        b'FILES=20\r\nBUFFERS=10\r\nSHELL=C:\\AMDESK\\COMMAND.COM\r\n')
    vol.add_file('AUTOEXEC.BAT',
        b'@ECHO OFF\r\nPATH C:\\AMDESK;C:\\DOS\r\n'
        b'ECHO Starting AMDesk desktop. Hold Ctrl+Q in desktop to exit.\r\n'
        b'C:\\AMDESK\\AMDESK.COM\r\n')
    for name,data in progs.items():
        vol.add_file('AMDESK/'+name,data)
    vol.add_file('AMDESK/README.TXT',readme)
    vol.add_file('AMDESK/MANUAL.TXT',manual)
    vol.add_file('AMDESK/LICENSE.TXT',licence)
    vol.add_file('AMDESK/AMDESK.INI',
        b'; AMDesk settings - hand-editable\r\nPATTERN=2\r\n'
        b'MOUSE_SPEED=2\r\nVIEW=ICONS\r\nSORT=NAME\r\nDISPLAY=AUTO\r\nTHEME=TEAL\r\nBOOT=DESK\r\nBOOTTIME=30\r\n')
    vdata=vol.finalize()
    hd[part_lba*512:part_lba*512+len(vdata)]=vdata
    open(os.path.join(OUT,'amdesk-hd-30mb.img'),'wb').write(bytes(hd))
    print('images written')
def sha256(path):
    h=hashlib.sha256()
    with open(path,'rb') as f:
        for chunk in iter(lambda:f.read(65536),b''):
            h.update(chunk)
    return h.hexdigest()
def package(kernel,progs):
    try:
        subprocess.run([sys.executable,os.path.join(ROOT,'build','make_label.py')],
                       check=True,capture_output=True,text=True)
    except Exception as e:
        print('label regeneration skipped:',e)
    # source + docs + images zip
    zpath=os.path.join(OUT,'amdesk-os-1.0.zip')
    with zipfile.ZipFile(zpath,'w',zipfile.ZIP_DEFLATED) as z:
        for fn in sorted(os.listdir(OUT)):
            if fn.endswith('.img') or fn.endswith(('.pdf','.png','.txt')):
                z.write(os.path.join(OUT,fn),'amdesk-os-1.0/'+fn)
        for base,dirs,files in os.walk(SRC):
            for fn in files:
                if fn.endswith(('.c','.h','.asm')):
                    z.write(os.path.join(base,fn),
                            'amdesk-os-1.0/src/'+fn)
        for fn in ['build.py','mkfat.py','make_label.py']:
            z.write(os.path.join(ROOT,'build',fn),'amdesk-os-1.0/build/'+fn)
        for fn in ['README.md','RELEASE-NOTES.md']:
            p=os.path.join(ROOT,fn)
            if os.path.exists(p):
                z.write(p,'amdesk-os-1.0/'+fn)
                shutil.copy(p,os.path.join(OUT,fn))
        for fn in os.listdir(os.path.join(ROOT,'docs')):
            z.write(os.path.join(ROOT,'docs',fn),'amdesk-os-1.0/docs/'+fn)
        shots=os.path.join(ROOT,'screenshots')
        if os.path.isdir(shots):
            for fn in sorted(os.listdir(shots)):
                if fn.endswith('.png'):
                    z.write(os.path.join(shots,fn),
                            'amdesk-os-1.0/screenshots/'+fn)
    sums=[]
    for fn in sorted(os.listdir(OUT)):
        if fn=='SHA256SUMS':
            continue
        p=os.path.join(OUT,fn)
        if os.path.isfile(p):
            sums.append(f"{sha256(p)}  {fn}")
    open(os.path.join(OUT,'SHA256SUMS'),'w').write('\n'.join(sums)+'\n')
    print('\n'.join(sums))
if __name__=='__main__':
    kernel,progs=build_all()
    make_images(kernel,progs)
    package(kernel,progs)
