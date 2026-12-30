"""same.py: every function of the network core and USB core: is the machine code of TheA1200 the same as that of our build (registers and addresses aside)?
Then the structures are laid out the same way. Runs in omega-kbuild."""
from __future__ import print_function
import subprocess,re,glob,sys,bisect
O='aarch64-linux-gnu-objdump'; B=0xffffffc000080000; img=open('/o/work/Image','rb').read()
K={}; adr=[]
for l in open('/o/work/kallsyms.txt'):
    p=l.split()
    if len(p)==3: a=int(p[0],16); adr.append(a); K.setdefault(p[2],[]).append(a)
adr=sorted(set(adr)); REG=re.compile(r'\b[wx](\d+|zr)\b')
def norm(s): return REG.sub('r',re.sub(r'\s+',' ',re.sub(r'\s*(//|<).*','',s)).strip())
import collections
def off(L):
    c=collections.Counter(m.group(1) for x in L if x for m in [re.search(r'^(?:ld|st)\w+ .*\[r,#(\d+)\]',x)] if m); return c
def run(c): return subprocess.Popen(c,stdout=subprocess.PIPE).communicate()[0].decode('latin1').splitlines()
open('/tmp/text','wb').write(img)
dev={}
for l in run([O,'-D','-b','binary','-m','aarch64','--stop-address=0x4ce000','/tmp/text']):
    p=l.split('\t')
    if len(p)>=3:
        try: dev[int(p[0].strip().rstrip(':'),16)]=norm(' '.join(p[2:]))
        except ValueError: pass
order=[]; good=bad=miss=0; out=[]; names=set()
for o in sys.argv[1:]:
    for f in sorted(x for x in glob.glob('/k/out/'+o) if not x.endswith('built-in.o')):
        fn=None; F={}
        for l in run([O,'-dr',f]):
            m=re.match(r'^[0-9a-f]+ <(.*)>:$',l)
            if m: fn=m.group(1); F[fn]=[]; continue
            if fn is None: continue
            if 'R_AARCH64' in l:
                if F[fn]: F[fn][-1]=None
                continue
            p=l.split('\t')
            if len(p)>=3: F[fn].append(norm(' '.join(p[2:])))
        for n,ins in F.items():
            if len(K.get(n,[]))!=1: miss+=1; continue
            a=K[n][0]; e=adr[bisect.bisect(adr,a)]; d=[dev.get(x-B,'?') for x in range(a,e,4)]
            J=lambda s: re.match(r'^(b|bl|cb|tb|b\.|adr|\.)',s)
            while ins and (ins[-1] is None or ins[-1]=='nop'or ins[-1].startswith('.')) and len(ins)>len(d): ins.pop()
            x=[(i,p,q) for i,(p,q) in enumerate(zip(d,ins)) if q is not None and p!=q and not (J(p) and J(q))]
            if len(d)-len(ins) in range(0,4) and not x: good+=1; names.add(n)
            elif off(d)==off(ins): order.append(n)
            else: bad+=1; out.append((f.split('/')[-1],n,len(d),len(ins),'theirs',dict(off(d)-off(ins)),'ours',dict(off(ins)-off(d))))
print('functions the same:',good,' other order only:',len(order),' not the same:',bad,' not found or double:',miss)
for x in out[:int(60)]: print(*x)
