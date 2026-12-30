#!/bin/sh
# builds the busybox of OMEGA-net from the unchanged busybox 1.36.1 source (needs arm-linux-gnueabihf-gcc and busybox-1.36.1.tar.bz2 next to this file)
set -e; here=$(cd "$(dirname "$0")"; pwd); rm -rf /tmp/bb; mkdir /tmp/bb; cd /tmp/bb; tar xjf $here/busybox-1.36.1.tar.bz2 --strip-components=1
make allnoconfig >/dev/null 2>&1
on() { for o in "$@"; do sed -i "/^CONFIG_$o=/d;/^# CONFIG_$o is/d" .config; echo "CONFIG_$o=y" >>.config; done; }
on LFS SHOW_USAGE FEATURE_BUFFERS_USE_MALLOC CAT CP CUT MKDIR RMDIR RM MV LS SED SLEEP FLOAT_DURATION FEATURE_FANCY_SLEEP SYNC SETSID ECHO PRINTF TEST TEST1 KILL CHMOD TAIL HEAD GREP TR WC MOUNT DMESG \
 ASH SHELL_ASH SH_IS_ASH ASH_ECHO ASH_PRINTF ASH_TEST ASH_JOB_CONTROL FEATURE_SH_MATH FEATURE_SH_EXTRA_QUIET FEATURE_SED_EMBEDED_NEWLINE \
 INSMOD LSMOD RMMOD FEATURE_CHECK_TAINTED_MODULE IFCONFIG FEATURE_IFCONFIG_STATUS FEATURE_IFCONFIG_BROADCAST_PLUS ROUTE PING FEATURE_FANCY_PING NSLOOKUP FEATURE_NSLOOKUP_BIG WGET NETSTAT ARP NC NC_SERVER MD5SUM
sed -i '/CONFIG_CROSS_COMPILER_PREFIX/d;/CONFIG_EXTRA_CFLAGS/d' .config
echo 'CONFIG_CROSS_COMPILER_PREFIX="arm-linux-gnueabihf-"' >>.config; echo 'CONFIG_EXTRA_CFLAGS="-marm -march=armv7-a -mfpu=vfpv3-d16"' >>.config
yes "" | make oldconfig >/dev/null 2>&1; make -j2 >/tmp/bb/log 2>&1 || { tail -20 /tmp/bb/log; exit 1; }
cp .config $here/config; cp busybox $here/busybox; ls -la busybox; arm-linux-gnueabihf-readelf -d busybox | grep NEEDED; arm-linux-gnueabihf-readelf -V busybox | grep -oE "GLIBC_[0-9.]+" | sort -uV | tail -1
