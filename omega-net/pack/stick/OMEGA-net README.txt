OMEGA-net: fast internet for TheA1200
=====================================

What you need
- TheA1200 with firmware 1.0.5 (the only one we have tested)
- OMEGA Carousel 0.9.4 or newer on your USB stick
- An OMEGA Modem (ESP32-S3 SuperMini) with firmware v1.6-beta or newer,
  connected to your Wi-Fi

How to install
1. Copy the folders OMEGA-net and Programs to your USB stick, next to the
   folder OMEGA-car.
2. Put the stick and the OMEGA Modem in TheA1200 and switch it on.
3. Start OMEGA Carousel. At the top right "Internet" turns green.

Internet on Workbench
Start "Workbench + Fast Internet" (F3 in the Carousel). It uses TheA1200's own
Workbench on your stick, so start that one once before, from the normal menu.
You do not need MiamiDX. AWeb, IBrowse and other programs find the internet by
themselves. Your stick is the disk STICK: there.
Do you have your own set-up? Add this line to its .cfg file:
  bsdsocket_emu=true

What it does
It loads the network drivers that are missing in TheA1200 into memory and
gives the modem its address. Nothing is written to TheA1200 itself. Remove the
folder or the stick, switch off and on, and everything is as it was.
There is no telnet and no ssh: nobody can log in from outside.

It reaches about 0.3 to 0.5 MB per second here, depending on your Wi-Fi.

Does it not work? Tell us which firmware your TheA1200 has:
https://retroshop.hilverda.eu/feedback
