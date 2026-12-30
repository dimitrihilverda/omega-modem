# OMEGA Modem

Internet for the Workbench of TheA1200, over Wi-Fi. The board acts as a null modem on USB.
On the Amiga side MiamiDX dials in with PPP; the board passes the traffic on to your Wi-Fi.

[Install from your browser](https://retroshop.hilverda.eu/tools/omega-flasher) ·
[Downloads](https://github.com/dimitrihilverda/omega-modem/releases) · [RetroShop](https://retroshop.hilverda.eu/projecten)

See also [OMEGA-Floppy](https://github.com/dimitrihilverda/omega-floppy): a wireless floppy drive.

Tested on a real TheA1200 on 22 December 2026 with an ESP32-S3 SuperMini: `MiamiPing` to the modem,
to 1.1.1.1 and to aminet.net all answered.

## What you need

- An ESP32-S3 SuperMini and a USB-C **data** cable
- TheA1200 with a USB stick that holds Retro Games' WHDLoad package (without it the carousel says that it is missing)
- 2.4 GHz Wi-Fi

## Manual

### 1. Install the firmware

Use the [web flasher](https://retroshop.hilverda.eu/tools/omega-flasher), or flash the merged image yourself:

```
esptool --chip esp32s3 write-flash 0x0 omega-modem.merged.bin
```

An ESP32-S3 SuperMini works; the same image is made for the Seeed XIAO ESP32-S3 (connect its antenna).
If there is no serial port, or the board already runs OMEGA Modem, hold **BOOT** while you plug it in: the running modem
no longer lets the computer reset it.

### 2. Connect it to your Wi-Fi

1. Power the board from any USB port.
2. Join the Wi-Fi network **`OMEGA-Modem`**, password **`gotek1234`**.
3. Open **http://192.168.4.1**, search for networks, choose yours, enter the password and save.
   From then on the page is also at **http://omega-modem.local** on your own network.

The modem restarts. Its own network stays on, and the same page then shows the live status: Wi-Fi, PPP,
bytes from and to the Amiga, and a log.

### 3. Prepare the USB stick

1. Start TheA1200's own Workbench once. That makes `thea1200_system.vhd` and `thea1200_work.vhd` on the stick.
2. Unzip `omega-modem-stick.zip` to the root of the stick.
3. Download these from [Aminet](https://aminet.net) and unpack them on your computer (7-Zip opens `.lha`):

| File | Unpack to |
|---|---|
| `util/libs/mui38usr.lha` | `Tools/MUI/` |
| `comm/tcp/MiamiDx10cmain.lha` and `comm/tcp/MiamiDx10c-MUI.lha` | `Tools/MiamiDx/` (so that `Tools/MiamiDx/MiamiDx10_Install/` exists) |

MiamiDX is shareware. Without a key it runs as a demo that disconnects after an hour.

### 4. Install MUI and MiamiDX

Plug in the modem and the stick, and start **Media Access > Programs > Workbench + Internet**. Your stick is
the disk `USB:`. Open a Shell and type:

```
Execute USB:Tools/MUI-Setup
Execute USB:Tools/MiamiDx-Setup
```

These scripts replace the MUI 3.8 installer, which stops here with `COPYLIB: Can't open file ""`.

### 5. Set up MiamiDX

Start it with `Run Miami:MiamiDx`.

| Page | Setting |
|---|---|
| Hardware | Type *Serial*, built-in serial driver, unit 0, 115200, **Xon/Xoff**, MTU 1500, **Use CD** on; under *Modem settings* turn **Null modem** on |
| Dialer | A new dialer called `NULL`, everything else empty |
| Interfaces | New: *PPP dial-out*, *Internet*, hardware SER, dialer NULL, IP and gateway dynamic, no authentication |

DNS is filled in by the modem (1.1.1.1 and 1.0.0.1).

Then go to **Interfaces** and press **Onl+GUI**. The *Online* button in the main window works only after that first time.
Save with **Settings > Save as default**, or MiamiDX forgets the null modem and waits for `CONNECT`.

### 6. Check it

```
MiamiPing 10.77.0.1      ; the modem itself
MiamiPing 1.1.1.1        ; the internet
MiamiPing aminet.net     ; names
```

### Optional: go online automatically

```
Copy USB:S/#? S:
Echo >>S:User-Startup "Run >NIL: <NIL: Execute S:Internet-Start"
```

MiamiDX then starts and connects with Workbench, and writes a report to `USB:internet-log.txt`.
`Execute S:Connect` connects again later. On a real TheA1200 it goes online by itself with Workbench.

## Software that uses it

| Program | Needs | Tried in WinUAE |
|---|---|---|
| AWeb 3.5 | ClassAct 3.3, AmiSSL 5 | http works; https failed on the sites tried |
| AmiFTP | ClassAct 3.3, reqtools.library | starts |
| AmigaAMP 3.35 | AHI 4.18, asyncio, mpega | starts; playing not tested |

## If it does not work

| What you see | What it means |
|---|---|
| Status page: *USB host not connected* | TheA1200 does not see the board. Try another port or cable |
| *From Amiga* stays 0 | Did you start the *Workbench + Internet* item? TheA1200's normal Workbench has no serial port. Test with `Echo >SER: "hello"` |
| Bytes arrive, but PPP stays in *establish* | MiamiDX is probably running a dial script: turn *Null modem* and *Use CD* on |
| MiamiDX does not start at all | Try it with JIT off in amiberry first. It has also run here with JIT on for both CPU and FPU, so JIT can be switched on again (F10) once it is online |
| Downloads or radio stall for seconds | Use this version of the modem and `serial_direct=true` in the .cfg (it is in the supplied menu item). Without it the emulator throws away waiting data when the Amiga is busy |
| Music or radio stutters | Use the current menu item: `cpu_throttle=-200` leaves the emulator time for sound, `sound_max_buff=4096` was the best buffer here (1024 crackled, 8192 stuttered). In AHI prefs a 14 bit stereo mode at 24000 Hz sounded clearly better than 8 bit |
| It worked, and now *USB host not connected* or no answer with several boards plugged in | Switch TheA1200 off and on, and wait about 20 seconds in the carousel before you start the item. See *Together with other USB boards* |
| *Dropped* keeps rising | The emulator is not reading the port |

## Together with other USB boards

The emulator knows a serial port only by its number, and Linux gives out the numbers in the order in which the boards appear.
The menu item expects the modem on `/dev/ttyACM0`. So a few seconds after power-on the modem leaves the USB bus for a moment and
comes back first. An [OMEGA-Floppy](https://github.com/dimitrihilverda/omega-floppy) with v0.20-beta or newer does the same and comes second.
A real Greaseweazle on the same hub came third here.

After switching TheA1200 on, wait about 20 seconds in the carousel. Switch it off and on again after you update or replug a board.

## Fast internet: the USB network card (since v1.6-beta)

Beside the serial port the board also shows up as a USB network card (CDC-ECM, "OMEGA Network"). The emulated
serial port gives about 11 KB per second. The network card skips it and reaches 0.3 to 0.5 MB per second on my own
TheA1200, depending on the Wi-Fi.

TheA1200 has no drivers for a network card out of the box. **OMEGA-net** brings them:

1. You need [OMEGA Carousel](https://retroshop.hilverda.eu/tools/omega-carousel/) 0.9.4 or newer on your USB stick, and
   this modem with v1.6-beta or newer, connected to your Wi-Fi.
2. Unzip `omega-net-0.1-beta.zip` ([release](https://github.com/dimitrihilverda/omega-modem/releases/tag/omega-net-0.1-beta))
   and copy the folders `OMEGA-net` and `Programs` to the stick, next to the folder `OMEGA-car`.
3. Switch TheA1200 off and on and start OMEGA Carousel. At the top right, *Internet* turns green.
4. Press F3 and start *Workbench + Fast Internet*. It uses TheA1200's own Workbench on your stick, so start that one once
   before. You do not need MiamiDX: Amiga programs use the emulator's own bsdsocket.library. For a set-up of your own, add
   `bsdsocket_emu=true` to its .cfg file.

The drivers are loaded into memory, nothing is written to TheA1200 itself. Tested on one TheA1200 with firmware 1.0.5. The
source is in [omega-net](omega-net) (GPL version 2). Without the drivers TheA1200 ignores the card and you use the modem as
before; the status page then says *not in use* behind *USB network card*.

## Security

The `OMEGA-Modem` network stays on and its default password is public. Someone nearby could use it to change the
Wi-Fi settings. You can build your own with another password: `idf.py menuconfig` > *OMEGA PPP Modem*.

## Update over Wi-Fi

Open the page on your home network, choose `omega-modem-app.bin` from the release under **Update**, and switch TheA1200
off and on when it is done. Your settings stay. This works from the version that has the *Update* section; go there once with
the web flasher. It is refused on the modem's own `OMEGA-Modem` network, whose password is public.

## For developers

PPP runs over the USB-OTG unit of the ESP32-S3 with TinyUSB (303a:4001, CDC-ACM, `/dev/ttyACM0` on TheA1200), and the log goes to
UART0 (GPIO43/44) and the status page. In `idf.py menuconfig` you can choose a UART instead, for boards with a
USB bridge chip. `tools/ppp_probe.py` checks from a PC whether the modem answers PPP.

Build with ESP-IDF v6.0.1: `idf.py set-target esp32s3 && idf.py build && idf.py merge-bin -o omega-ppp-modem-merged.bin`;
flash the result at `0x0`. `tools/package.py` makes the release files.

## Credits and licence

The PPP and NAT core comes from [DIYTechnologist/thea1200_esp_wifi](https://github.com/DIYTechnologist/thea1200_esp_wifi)
(MIT, commit `331bfb2`). New here: native USB instead of a bridge chip, Wi-Fi setup on a web page, the status page
and Xon/Xoff in software.
The trick that makes the menu item comes from [szkrawcz/thea1200-real-floppy](https://github.com/szkrawcz/thea1200-real-floppy).

MIT, see [LICENSE](LICENSE). The folder `omega-net` is GPL version 2, like the Linux it is built from. This project is not affiliated with Retro Games Ltd. MUI, MiamiDX, Kickstart ROMs and
Workbench are not included.
