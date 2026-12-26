#include "usb_ethernet.h"
#include "sdkconfig.h"

#if CONFIG_THEA_TRANSPORT_USB
#include "status.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_netif_defaults.h"
#include "tinyusb.h"
#include "device/usbd_pvt.h"
#include "dhcpserver/dhcpserver.h"

static const char *TAG = "usbnet";

#define QUEUE_LEN       24      /* frames waiting for USB, 36 KB at most */
#define FRAME_CAP       1514
#define SEND_MS         200     /* a host that takes nothing: drop, do not hang */

typedef struct {
    uint16_t len;
    uint8_t  data[];
} frame_t;

static esp_netif_t  *s_netif;
static QueueHandle_t s_queue;
static SemaphoreHandle_t s_tried;
static char          s_mac[13], s_peer[16];
/* Only after a frame from the host is its side open for certain. Sending before
 * that would make TinyUSB use endpoint 0, that of the control messages. */
static volatile bool s_live;

const char *usb_ethernet_mac_string(void) { return s_mac; }
const char *usb_ethernet_peer(void) { return s_peer; }

void usb_ethernet_reset(void)
{
    s_live = false;
    s_peer[0] = 0;
    g_status.eth_live = false;
}

/* What TinyUSB's network class asks of us. All of it runs in the USB task. */
uint8_t tud_network_mac_address[6];     /* of the host; only RNDIS reads it here */

void tud_network_init_cb(void) {}

/* The address the host uses, asked for or set by hand: from its own packets. */
static void note_peer(const uint8_t *f, uint16_t size)
{
    if (size >= 34 && f[12] == 0x08 && f[13] == 0x00 &&
        f[26] == 10 && f[27] == 78 && f[28] == 0) {
        char now[16];
        snprintf(now, sizeof(now), "10.78.0.%u", f[29]);
        if (strcmp(now, s_peer)) {
            strlcpy(s_peer, now, sizeof(s_peer));
            ESP_LOGI(TAG, "Linux on TheA1200 has address %s", s_peer);
        }
    }
}

bool tud_network_recv_cb(const uint8_t *src, uint16_t size)
{
    if (size) {
        s_live = true;
        note_peer(src, size);
        g_status.eth_live = true;
        g_status.eth_rx_frames++;
        g_status.eth_rx_bytes += size;
        void *copy = malloc(size);      /* lwIP keeps it, src is needed again */
        if (copy) {
            memcpy(copy, src, size);
            esp_netif_receive(s_netif, copy, size, copy);
        } else {
            g_status.eth_dropped++;
        }
    }
    tud_network_recv_renew();
    return true;
}

uint16_t tud_network_xmit_cb(uint8_t *dst, void *ref, uint16_t arg)
{
    memcpy(dst, ((frame_t *)ref)->data, arg);
    return arg;
}

static volatile bool s_taken;

static void send_in_usb_task(void *arg)
{
    frame_t *f = arg;
    s_taken = s_live && tud_mounted() && tud_network_can_xmit(f->len);
    if (s_taken) {
        tud_network_xmit(f, f->len);    /* copies it */
    }
    xSemaphoreGive(s_tried);
}

/* From the TCP/IP task, which must not wait for a host. */
static esp_err_t to_host(void *h, void *buffer, size_t len)
{
    if (!s_live || !tud_mounted() || len > FRAME_CAP) {
        return ESP_OK;
    }
    frame_t *f = malloc(sizeof(*f) + len);
    if (f) {
        f->len = len;
        memcpy(f->data, buffer, len);
        if (xQueueSend(s_queue, &f, 0) == pdTRUE) {
            return ESP_OK;
        }
        free(f);
    }
    g_status.eth_dropped++;
    return ESP_ERR_NO_MEM;
}

static void free_rx(void *h, void *buffer)
{
    free(buffer);
}

static void tx_task(void *arg)
{
    frame_t *f;
    for (;;) {
        xQueueReceive(s_queue, &f, portMAX_DELAY);
        TickType_t start = xTaskGetTickCount();
        bool sent = false;
        while (s_live && tud_mounted() && !sent &&
               xTaskGetTickCount() - start < pdMS_TO_TICKS(SEND_MS)) {
            /* the frame before may still be on its way */
            if (tud_network_can_xmit(f->len)) {
                usbd_defer_func(send_in_usb_task, f, false);
                xSemaphoreTake(s_tried, portMAX_DELAY);
                sent = s_taken;
            }
            if (!sent) {
                vTaskDelay(1);
            }
        }
        if (sent) {
            g_status.eth_tx_frames++;
            g_status.eth_tx_bytes += f->len;
        } else {
            g_status.eth_dropped++;
        }
        free(f);
    }
}

esp_err_t usb_ethernet_init(void)
{
    /* Linux calls a card "eth0" only when its address comes from a factory
     * range; one made up by ourselves becomes "usb0", where nothing looks. */
    uint8_t host[6], own[6];
    ESP_ERROR_CHECK(esp_read_mac(host, ESP_MAC_ETH));
    memcpy(own, host, 6);
    own[0] |= 0x02;
    snprintf(s_mac, sizeof(s_mac), "%02X%02X%02X%02X%02X%02X",
             host[0], host[1], host[2], host[3], host[4], host[5]);

    s_queue = xQueueCreate(QUEUE_LEN, sizeof(frame_t *));
    s_tried = xSemaphoreCreateBinary();
    if (!s_queue || !s_tried) {
        return ESP_ERR_NO_MEM;
    }

    static const esp_netif_ip_info_t ip = {
        .ip      = { .addr = ESP_IP4TOADDR(10, 78, 0, 1) },
        .gw      = { .addr = ESP_IP4TOADDR(10, 78, 0, 1) },
        .netmask = { .addr = ESP_IP4TOADDR(255, 255, 255, 0) },
    };
    const esp_netif_inherent_config_t base = {
        .flags = ESP_NETIF_DHCP_SERVER | ESP_NETIF_FLAG_AUTOUP,
        .ip_info = &ip,
        .if_key = "USB_ETH",
        .if_desc = "usb",
        .route_prio = 5,        /* never the way out: that is Wi-Fi */
    };
    const esp_netif_driver_ifconfig_t driver = {
        .handle = (void *)1,
        .transmit = to_host,
        .driver_free_rx_buffer = free_rx,
    };
    const esp_netif_config_t cfg = {
        .base = &base,
        .driver = &driver,
        .stack = ESP_NETIF_NETSTACK_DEFAULT_ETH,
    };
    s_netif = esp_netif_new(&cfg);
    if (!s_netif) {
        return ESP_FAIL;
    }
    ESP_ERROR_CHECK(esp_netif_set_mac(s_netif, own));

    /* the lease carries a name server too, the same one as over PPP */
    uint8_t offer = OFFER_DNS;
    ESP_ERROR_CHECK(esp_netif_dhcps_option(s_netif, ESP_NETIF_OP_SET,
                    ESP_NETIF_DOMAIN_NAME_SERVER, &offer, sizeof(offer)));
    esp_netif_dns_info_t dns = { .ip.type = ESP_IPADDR_TYPE_V4 };
    dns.ip.u_addr.ip4.addr = esp_ip4addr_aton(CONFIG_THEA_PPP_DNS1);
    ESP_ERROR_CHECK(esp_netif_set_dns_info(s_netif, ESP_NETIF_DNS_MAIN, &dns));

    memcpy(tud_network_mac_address, host, 6);

    esp_netif_action_start(s_netif, NULL, 0, NULL);
    esp_netif_action_connected(s_netif, NULL, 0, NULL);
    ESP_ERROR_CHECK(esp_netif_napt_enable(s_netif));

    if (xTaskCreate(tx_task, "usbnet_tx", 3072, NULL, 9, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}
#else
const char *usb_ethernet_peer(void) { return ""; }
#endif
