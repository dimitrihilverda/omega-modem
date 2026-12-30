# OMEGA-net: network drivers for TheA1200

The Linux in TheA1200 (kernel 3.10.65, Allwinner H6) was built without IPv4 and without USB network cards.
This builds the four missing pieces as modules, from the open kernel source: `ipv4`, `mii`, `usbnet` and `cdc_ether`.
They are loaded into memory, nothing is written to TheA1200.

Tested with firmware 1.0.5 and the OMEGA Modem (ESP32-S3).

## Building
The large archives (the kernel part and BusyBox 1.36.1) are in `omega-net-0.1-beta-source.zip` of the
[release](https://github.com/dimitrihilverda/omega-modem/releases/tag/omega-net-0.1-beta), together with everything in this folder.

1. `docker build -t omega-kbuild docker` (Ubuntu 16.04 with gcc 4.9.3, the compiler generation of the original kernel)
2. Unpack `pack/linux-3.10.65-h6-part.tar.xz` in `/k` of the container, this folder is `/o`
3. `sh /o/prepare.sh`, then `sh /o/build.sh`. The modules are in `out/`

`testpack.sh` does all of this in an empty container and compares the result byte for byte.
`busybox/build.sh` builds the BusyBox.

## How it works
- `linux-3.10.65-h6-part.tar.xz` is the unchanged part that is needed of
  https://github.com/orangepi-xunlong/OrangePiH6_kernel, commit `dbcd5dc37b57ea78ffc52fd43e24d6f0af73bc77`.
- `work/a1200.config` are the build settings of the kernel in TheA1200, `work/a1200.symvers` the names and check numbers it exports.
- `src/omega.h` stands in front of every file of `net/ipv4`, `src/omega.c` starts the parts in the right order and fills in
  what this kernel has but does not export (looked up by name) or does not have (accounting per group and per user).

The structures are the same as in the kernel of TheA1200: that was checked function by function in the machine code
(`same.py`, `pair.py`), because the check numbers of the open source differ in the description of one structure, not in its layout.

## Licence
GPL version 2, like Linux and BusyBox.
