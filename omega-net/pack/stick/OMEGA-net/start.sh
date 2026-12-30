#!/bin/sh
# Started once by the kernel (uevent_helper) at the request of the OMEGA Network item.
# Must return at once: net.sh goes on by itself.
b=/tmp/omega-net/busybox
$b mkdir /tmp/omega-net/started 2>/dev/null || exit 0
echo >/sys/kernel/uevent_helper
OMEGA_HERE=/tmp/omega-net $b setsid $b sh /tmp/omega-net/net.sh </dev/null >/dev/null 2>&1 &
exit 0
