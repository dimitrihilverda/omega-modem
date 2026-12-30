#!/bin/sh
# OMEGA network for TheA1200. Waits for the OMEGA Modem (USB 303a with a network part) and
# gives it its address, also after the board was unplugged. No telnet, no ssh, memory only.
# Used by the starter (OMEGA_HERE is set) and by /etc/init.d/S98omega-net.
here=${OMEGA_HERE:-/etc/init.d/omega-net}
proc=${OMEGA_PROC:-/proc}
bb=$here/busybox        # TheA1200 itself has no ifconfig and route
log=/tmp/omega-net.log
$bb mkdir /tmp/omega-net.lock 2>/dev/null || exit 0
say() { echo "$($bb cut -d' ' -f1 $proc/uptime 2>/dev/null) $*" >>$log; }
have_board() {
    for d in /sys/bus/usb/devices/*:*; do
        c=; s=; v=
        read -r c 2>/dev/null <"$d/bInterfaceClass"
        read -r s 2>/dev/null <"$d/bInterfaceSubClass"
        [ "$c$s" = 0206 ] || continue
        read -r v 2>/dev/null <"${d%:*}/idVendor"
        [ "$v" = 303a ] && return 0
    done
    return 1
}
find_card() {
    card=; index=
    for d in /sys/class/net/*; do
        v=
        [ -r "$d/device/../idVendor" ] && read -r v 2>/dev/null <"$d/device/../idVendor"
        [ "$v" = 303a ] && card=${d##*/} && read -r index <"$d/ifindex"
    done
    [ -n "$card" ]
}
say "waiting for the OMEGA Modem"
loaded=
done_index=
while :; do
    if [ -z "$loaded" ] && have_board; then
        for m in ipv4 mii usbnet cdc_ether; do
            [ -d /sys/module/$m ] && continue
            $bb insmod $here/$m.ko; say "$m: $?"
        done
        $bb ifconfig lo 127.0.0.1 up
        loaded=1
    fi
    if [ -n "$loaded" ] && find_card && [ "$index" != "$done_index" ]; then
        if $bb ifconfig "$card" 10.78.0.2 netmask 255.255.255.0 up; then
            done_index=$index
            $bb route add default gw 10.78.0.1 dev "$card"
            # the emulator reads /etc/resolv.conf, which points to this file
            printf 'nameserver 1.1.1.1\nnameserver 1.0.0.1\n' >/tmp/resolv.conf
            $bb chmod 644 /tmp/resolv.conf
            $bb ping -c 3 -W 2 10.78.0.1 >/dev/null 2>&1; say "$card up, board answers: $?"
        fi
    fi
    $bb sleep 3
done
