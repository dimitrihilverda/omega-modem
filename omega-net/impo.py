"""impo.py <file.ko> <symvers>: the names a driver asks for with their check numbers, compared with the kernel"""
import struct,sys
d=open(sys.argv[1],'rb').read(); K={l.split('\t')[1]:int(l.split('\t')[0],16) for l in open(sys.argv[2])}
so=struct.unpack('<Q',d[40:48])[0]; es,n,st=struct.unpack('<HHH',d[58:64]); S=[struct.unpack('<IIQQQQIIQQ',d[so+es*i:so+es*i+64]) for i in range(n)]
nm=lambda i:(lambda p:d[p:d.index(b'\0',p)].decode())(S[st][4]+S[i][0])
for i in range(n):
    if nm(i)=='__versions':
        o,l=S[i][4],S[i][5]; V=[(d[p+8:p+64].split(b'\0')[0].decode(),struct.unpack('<Q',d[p:p+8])[0]) for p in range(o,o+l,64)]
        bad=[(s,hex(c),hex(K[s]) if s in K else 'not in the kernel') for s,c in V if K.get(s)!=c]; print(sys.argv[1].split('/')[-1],len(V),'names, different:',len(bad),bad[:12])
