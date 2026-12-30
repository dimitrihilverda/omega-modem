#!/bin/sh
# pack.sh: makes the two archives (in the container omega-kbuild)
set -e; cd /o/pack; rm -f OMEGA-net.tar OMEGA-net-source.tar
python - <<'P'
import zipfile,os
def z(n,items):
    with zipfile.ZipFile(n,'w',zipfile.ZIP_DEFLATED) as f:
        for a,b in items: f.write(a,b)
def tree(d,to): return sorted((os.path.join(r,x),os.path.join(to,os.path.relpath(os.path.join(r,x),d))) for r,_,fs in os.walk(d) for x in fs)
z('omega-net-0.1-beta.zip',tree('stick',''))
O='/o/'; own=['README.md','prepare.sh','build.sh','sourcepack.sh','testpack.sh','same.py','pair.py','ksyms.py','impo.py','docker/Dockerfile','work/a1200.config','work/a1200.symvers','busybox/build.sh','busybox/config','busybox/busybox-1.36.1.tar.bz2','src/Kbuild','src/omega.c','src/omega.h','pack/linux-3.10.65-h6-part.tar.xz','pack.sh','pack/stick/OMEGA-net/licences/licences.txt','pack/stick/Programs/Workbench + Fast Internet.cfg','pack/stick/OMEGA-net README.txt','pack/stick/OMEGA-net/net.sh','pack/stick/OMEGA-net/start.sh','pack/stick/OMEGA-net/licences/GPL-2.0.txt']
z('omega-net-0.1-beta-source.zip',[(O+x,'OMEGA-net-source/'+x) for x in own])
P
ls -la /o/pack
