#!/bin/sh
# prepare.sh: sets up the kernel source with the build settings of TheA1200 itself (in the container omega-kbuild)
set -e
export ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu-
cd /k/linux; mkdir -p /k/out; cp /o/work/a1200.config /k/out/.config
yes '' | make -s O=/k/out oldconfig >/k/out/oldconfig.log 2>&1 || { tail -20 /k/out/oldconfig.log; exit 1; }
diff /o/work/a1200.config /k/out/.config | head -40
make -s O=/k/out modules_prepare 2>&1 | tail -20
ls -la /k/out/include/generated/autoconf.h
