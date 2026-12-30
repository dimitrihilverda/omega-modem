"""pair.py <known good.ko> <ours.ko>: are the fields of all structures used at the same places? Compares per function the positions in load and store instructions."""
from __future__ import print_function
import subprocess,re,sys,collections
def funcs(p):
    F={}; fn=None
    for l in subprocess.Popen(['aarch64-linux-gnu-objdump','-dr',p],stdout=subprocess.PIPE).communicate()[0].decode('latin1').splitlines():
        m=re.match(r'^[0-9a-f]+ <(.*)>:$',l)
        if m: fn=m.group(1); F.setdefault(fn,[]).append([]); continue
        if fn is None: continue
        if 'R_AARCH64' in l:
            if F[fn][-1]: F[fn][-1][-1]=None
            continue
        q=l.split('\t')
        if len(q)>=3: F[fn][-1].append(re.sub(r'\b[wx](\d+|zr)\b','r',re.sub(r'\s*(//|<).*','',' '.join(q[2:]))).strip())
    return F
def off(L): return collections.Counter(int(m.group(2)) for x in L if x for m in [re.search(r'^((?:ld|st)\w+) .*\[r,#(\d+)\]',x)] if m)
A,B=funcs(sys.argv[1]),funcs(sys.argv[2]); good=other=0; out=[]; TA=collections.Counter(); TB=collections.Counter()
for n in sorted(set(A)&set(B)):
    if len(A[n])!=1 or len(B[n])!=1: continue
    a,b=off(A[n][0]),off(B[n][0]); TA.update(set(a)); TB.update(set(b))
    if a==b: good+=1
    elif set(a)==set(b): other+=1
    else: out.append((n,len(A[n][0]),len(B[n][0]),'known',sorted(set(a)-set(b)),'ours',sorted(set(b)-set(a))))
print('same positions:',good,' same but another count:',other,' different:',len(out))
print('positions only used by the known good one:',sorted(set(TA)-set(TB)),' only by ours:',sorted(set(TB)-set(TA)))
for x in sorted(out,key=lambda x:-len(x[4])-len(x[6]))[:45]: print(*x)
