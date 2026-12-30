#!/bin/sh
# sourcepack.sh: the part of the kernel source that is needed to build the drivers, unchanged, in one archive
set -e; cd /k/linux
{ find . -path ./.git -prune -o \( -name 'Makefile*' -o -iname '*kconfig*' -o -name 'Kbuild*' \) -type f -print; find include arch/arm64 scripts security/selinux/include tools/include arch/x86/syscalls -type f; ls net/ipv4/*.c net/ipv4/*.h net/core/secure_seq.c drivers/net/mii.c drivers/net/usb/usbnet.c drivers/net/usb/cdc_ether.c kernel/bounds.c COPYING README MAINTAINERS; find kernel -name 'timeconst*' -type f; } | sed 's#^\./##' | sort -u >/tmp/list
wc -l </tmp/list; tar --owner=0 --group=0 --transform 's#^#linux/#' -cJf /o/pack/linux-3.10.65-h6-part.tar.xz -T /tmp/list; ls -la /o/pack
