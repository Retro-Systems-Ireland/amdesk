# FAT12/FAT16 image builder for AMDesk OS (GPL-3.0-only)
import struct, os, time

def dos_dt():
    t=time.localtime()
    date=((t.tm_year-1980)<<9)|(t.tm_mon<<5)|t.tm_mday
    tm=(t.tm_hour<<11)|(t.tm_min<<5)|(t.tm_sec//2)
    return date,tm

class FatImage:
    def __init__(self,total_secs,spc,root_entries,media,boot_code,label,serial=0x20261226,
                 spt=9,heads=2,hidden=0,fat_secs=None):
        self.total=total_secs; self.spc=spc; self.root_entries=root_entries
        self.media=media; self.spt=spt; self.heads=heads; self.hidden=hidden
        self.label=label; self.serial=serial
        root_secs=(root_entries*32+511)//512
        # iterate fat size
        if fat_secs is None:
            fat_secs=1
            for _ in range(10):
                data=total_secs-1-2*fat_secs-root_secs
                clusters=data//spc
                fat16 = clusters>=4085
                need=((clusters+2)*(2 if fat16 else 1.5)+511)//512
                if need<=fat_secs: break
                fat_secs=int(need)
        self.fat_secs=fat_secs
        self.root_secs=root_secs
        self.data_start=1+2*fat_secs+root_secs
        self.clusters=(total_secs-self.data_start)//spc
        self.fat16=self.clusters>=4085
        self.img=bytearray(total_secs*512)
        self.fat=bytearray(fat_secs*512)
        if self.fat16:
            struct.pack_into('<HH',self.fat,0,0xff00|media,0xffff)
        else:
            self.fat[0]=media; self.fat[1]=0xff; self.fat[2]=0xff
        self.next_cluster=2
        self.dirs={}  # path tuple -> list of (cluster) ; root special
        self.root_dir=bytearray(root_secs*512)
        self.subdirs={}  # path -> bytearray of dir data (clusters allocated at finalize? allocate now)
        self.subdir_cluster={}
        # boot sector
        bs=bytearray(boot_code[:512])
        struct.pack_into('<H',bs,11,512)
        bs[13]=spc
        struct.pack_into('<H',bs,14,1)
        bs[16]=2
        struct.pack_into('<H',bs,17,root_entries)
        struct.pack_into('<H',bs,19,total_secs if total_secs<65536 else 0)
        bs[21]=media
        struct.pack_into('<H',bs,22,fat_secs)
        struct.pack_into('<H',bs,24,spt)
        struct.pack_into('<H',bs,26,heads)
        struct.pack_into('<I',bs,28,hidden)
        struct.pack_into('<I',bs,32,total_secs if total_secs>=65536 else 0)
        bs[36]=0x80 if hidden else 0
        bs[38]=0x29
        struct.pack_into('<I',bs,39,serial)
        lab=label.encode()[:11].ljust(11,b' ')
        bs[43:54]=lab
        bs[54:62]=b'FAT16   ' if self.fat16 else b'FAT12   '
        bs[510]=0x55; bs[511]=0xaa
        self.img[0:512]=bs
        # volume label entry in root
        date,tm=dos_dt()
        ent=bytearray(32)
        ent[0:11]=lab; ent[11]=0x08
        struct.pack_into('<HH',ent,22,tm,date)
        self.root_dir[0:32]=ent

    def alloc_chain(self,nbytes):
        nclus=max(1,(nbytes+self.spc*512-1)//(self.spc*512))
        first=self.next_cluster
        for i in range(nclus):
            c=self.next_cluster; self.next_cluster+=1
            nxt=c+1 if i<nclus-1 else (0xffff if self.fat16 else 0xfff)
            self.set_fat(c,nxt)
        return first
    def set_fat(self,c,val):
        if self.fat16:
            struct.pack_into('<H',self.fat,c*2,val)
        else:
            off=c*3//2
            cur=self.fat[off]|(self.fat[off+1]<<8)
            if c&1: cur=(cur&0x000f)|(val<<4)
            else: cur=(cur&0xf000)|(val&0xfff)
            self.fat[off]=cur&0xff; self.fat[off+1]=(cur>>8)&0xff
    def cluster_off(self,c):
        return (self.data_start+(c-2)*self.spc)*512
    def write_data(self,first,data):
        off=self.cluster_off(first)
        assert off+len(data)<=len(self.img),             f'image overflow: need {off+len(data)} > {len(self.img)}'
        self.img[off:off+len(data)]=data
    @staticmethod
    def name83(name):
        name=name.upper()
        if '.' in name:
            base,ext=name.rsplit('.',1)
        else:
            base,ext=name,''
        assert 1<=len(base)<=8 and len(ext)<=3, name
        return base.ljust(8).encode()+ext.ljust(3).encode()
    def ensure_dir(self,path):
        # path like 'AMDESK' or 'AMDESK/SUB'
        parts=[p for p in path.replace('\\','/').split('/') if p]
        cur=''
        for i,part in enumerate(parts):
            parent=cur
            cur=cur+'/'+part if cur else part
            if cur in self.subdirs: continue
            data=bytearray(self.spc*512)
            first=self.alloc_chain(len(data))
            self.subdirs[cur]=data
            self.subdir_cluster[cur]=first
            date,tm=dos_dt()
            for nm,cl in ((b'.          ',first),
                          (b'..         ',self.subdir_cluster.get(parent,0))):
                ent=bytearray(32); ent[0:11]=nm; ent[11]=0x10
                struct.pack_into('<HH',ent,22,tm,date)
                struct.pack_into('<H',ent,26,cl)
                # place in data
                idx=0 if nm[1:2]==b' ' else 32
                data[idx:idx+32]=ent
            self.add_entry(parent,part,0x10,first,0)
        return cur
    def add_entry(self,dirpath,name,attr,cluster,size):
        if dirpath=='':
            buf=self.root_dir
        else:
            buf=self.subdirs[dirpath]
        date,tm=dos_dt()
        for i in range(0,len(buf),32):
            if buf[i]==0:
                ent=bytearray(32)
                ent[0:11]=self.name83(name)
                ent[11]=attr
                struct.pack_into('<HH',ent,22,tm,date)
                struct.pack_into('<H',ent,26,cluster)
                struct.pack_into('<I',ent,28,size)
                buf[i:i+32]=ent
                return
        raise Exception('directory full: '+dirpath)
    def add_file(self,path,data,attr=0x20):
        parts=[p for p in path.replace('\\','/').split('/') if p]
        name=parts[-1]; dirpath='/'.join(parts[:-1])
        if dirpath: self.ensure_dir(dirpath)
        if len(data)==0:
            first=0
        else:
            first=self.alloc_chain(len(data))
            self.write_data(first,data)
        self.add_entry(dirpath,name,attr,first,len(data))
    def finalize(self):
        # FATs
        for i in range(2):
            off=(1+i*self.fat_secs)*512
            self.img[off:off+len(self.fat)]=self.fat
        roff=(1+2*self.fat_secs)*512
        self.img[roff:roff+len(self.root_dir)]=self.root_dir
        for path,data in self.subdirs.items():
            self.write_data(self.subdir_cluster[path],bytes(data))
        return bytes(self.img)
