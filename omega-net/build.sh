#!/bin/sh
# build.sh: makes ipv4.ko, mii.ko, usbnet.ko and cdc_ether.ko for TheA1200 (in the container omega-kbuild, after prepare.sh). Result in /o/out
set -e
export ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu-
W=/k/mod; mkdir -p $W/ipv4/net $W/usb; K=/k/linux
cp /o/src/Kbuild /o/src/omega.c /o/src/omega.h $W/ipv4/; cp $K/net/ipv4/*.c $K/net/ipv4/*.h $W/ipv4/net/; cp $K/net/core/secure_seq.c $W/ipv4/
cp $K/drivers/net/mii.c $K/drivers/net/usb/usbnet.c $K/drivers/net/usb/cdc_ether.c $W/usb/; echo 'obj-m := mii.o usbnet.o cdc_ether.o' >$W/usb/Kbuild
cp /o/work/a1200.symvers /k/out/Module.symvers      # the check numbers of the machine itself
for d in ipv4 usb; do make -s -j3 -C $K O=/k/out M=$W/$d modules 2>&1 | grep -vE "^(make|  )" || true; done
mkdir -p /o/out; for f in ipv4/ipv4 usb/mii usb/usbnet usb/cdc_ether; do aarch64-linux-gnu-strip --strip-debug -o /o/out/${f#*/}.ko $W/$f.ko; done; ls -la /o/out
