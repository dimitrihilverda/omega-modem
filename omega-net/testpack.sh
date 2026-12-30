#!/bin/sh
# testpack.sh: builds the drivers from nothing but the archive and our own files, in an empty container, and compares them with out/
set -e; mkdir -p /k; cd /k; tar xJf /o/pack/linux-3.10.65-h6-part.tar.xz; mkdir -p /q; mkdir -p /q/work; cp -r /o/src /q/; cp /o/work/a1200.config /o/work/a1200.symvers /q/work/
sed 's#/o/#/q/#g' /o/prepare.sh >/q/prepare.sh; sed 's#/o/#/q/#g' /o/build.sh >/q/build.sh; sh /q/prepare.sh 2>&1 | tail -4; sh /q/build.sh 2>&1 | grep -E "rror|WARNING|\.ko"
for f in ipv4 mii usbnet cdc_ether; do cmp /q/out/$f.ko /o/out/$f.ko && echo "$f.ko: the same, byte for byte"; done
