#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"

/* A USB network card (CDC-ECM) beside the serial port, for a TheA1200 whose
 * Linux has network drivers. The Amiga then needs no PPP: the emulator's own
 * bsdsocket.library uses the network of Linux. */

/* The host's address on this network, as USB string. 12 hex digits. */
const char *usb_ethernet_mac_string(void);

/* Before the USB driver starts. */
esp_err_t usb_ethernet_init(void);

/* The host (re)configured us: silent until it has sent something. */
void usb_ethernet_reset(void);

/* Address given to the host, or "" */
const char *usb_ethernet_peer(void);
