"""ksyms.py <Image> <syms.txt> <out>: reads the table of exported names and their check numbers from the kernel of TheA1200 itself"""
import struct,sys
k=open(sys.argv[1],'rb').read(); B=0xffffffc000080000
a={l.split()[2]:int(l.split()[0],16) for l in open(sys.argv[2])}
def cstr(p): p-=B; return k[p:k.index(b'\0',p)].decode()
n=0
with open(sys.argv[3],'w',newline='\n') as o:
    for s in ('','_gpl'):
        t,e,c=a['__start___ksymtab'+s]-B,a['__stop___ksymtab'+s]-B,a['__start___kcrctab'+s]-B
        for i in range((e-t)//16):
            v,nm=struct.unpack('<QQ',k[t+16*i:t+16*i+16]); crc=struct.unpack('<Q',k[c+8*i:c+8*i+8])[0]
            o.write(f'0x{crc&0xffffffff:08x}\t{cstr(nm)}\tvmlinux\tEXPORT_SYMBOL{s.upper()}\n'); n+=1
print(n,'names')
