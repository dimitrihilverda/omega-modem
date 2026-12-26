#include "serial_transport.h"
#include "status.h"
#include "sdkconfig.h"
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"

#if CONFIG_THEA_TRANSPORT_USB
#include "freertos/semphr.h"
#include "freertos/stream_buffer.h"
#include "tinyusb.h"
#include "tinyusb_default_config.h"
#include "tinyusb_cdc_acm.h"
#include "usb_ethernet.h"
#include "soc/rtc_cntl_reg.h"
#include "soc/usb_serial_jtag_reg.h"
#else
#include "driver/uart.h"
#endif

static const char *TAG = "serial";

#define RX_RING_SIZE    4096
#define TX_RING_SIZE    4096
#define RX_CHUNK        512

#define XON             0x11
#define XOFF            0x13

static serial_rx_cb_t s_cb;
static void          *s_cb_ctx;

#if CONFIG_THEA_TRANSPORT_USB
/* ------------------------------------------------------------------------ */
/* Native USB: the USB-OTG unit with TinyUSB, as CDC-ACM                    */
/* ------------------------------------------------------------------------ */
/* Not the USB-Serial/JTAG unit, which is a serial port by itself: the host can
 * reset the chip through that, even into its loader, by moving DTR and RTS in a
 * certain order. An emulator that closes and reopens the port does so, and then
 * the modem was gone until the power went off. */

/* How long an XOFF from the Amiga may hold us before we carry on anyway. */
#define XOFF_MAX_MS     2000
/* When to appear on the bus, counted from power up. An OMEGA-Floppy on the same
 * TheA1200 comes at 4 s, so that the modem always gets the lowest number. */
#define ATTACH_MS       1500
#define RETURN_MS       4000    /* the OMEGA-Floppy: 7000 */
/* A baud rate no Amiga program uses: into the loader, to flash without BOOT. */
#define LOADER_BAUD     1234
/* What may wait for the Amiga, see tx_task. */
#define TX_QUEUE_SIZE   (40 * 1024)     /* a TCP window of 32 KB, escaped */

static SemaphoreHandle_t s_rx;
static volatile bool     s_loader;
static volatile bool     s_tx_flush;
static StreamBufferHandle_t s_tx;

void serial_transport_early(void)
{
    /* the loader has put the JTAG serial port on the bus: off with it */
    CLEAR_PERI_REG_MASK(USB_SERIAL_JTAG_CONF0_REG, USB_SERIAL_JTAG_USB_PAD_ENABLE);
}

static void to_loader(void)
{
    tud_disconnect();
    vTaskDelay(pdMS_TO_TICKS(100));
    SET_PERI_REG_MASK(USB_SERIAL_JTAG_CONF0_REG, USB_SERIAL_JTAG_USB_PAD_ENABLE);
    CLEAR_PERI_REG_MASK(RTC_CNTL_USB_CONF_REG, RTC_CNTL_SW_HW_USB_PHY_SEL |
                        RTC_CNTL_SW_USB_PHY_SEL | RTC_CNTL_USB_PAD_ENABLE);
    REG_WRITE(RTC_CNTL_OPTION1_REG, RTC_CNTL_FORCE_DOWNLOAD_BOOT);
    SET_PERI_REG_MASK(RTC_CNTL_OPTIONS0_REG, RTC_CNTL_SW_SYS_RST);
    for (;;) {}
}

static void on_rx(int itf, cdcacm_event_t *event)
{
    xSemaphoreGive(s_rx);
}

static void on_line_state(int itf, cdcacm_event_t *event)
{
    static bool was;
    bool dtr = event->line_state_changed_data.dtr;
    if (dtr && !was) {
        s_tx_flush = true;      /* opened: nothing of a session before */
        g_status.xoff = false;
    }
    was = dtr;
}

static void on_line_coding(int itf, cdcacm_event_t *event)
{
    g_status.baud = event->line_coding_changed_data.p_line_coding->bit_rate;
    if (event->line_coding_changed_data.p_line_coding->bit_rate == LOADER_BAUD) {
        s_loader = true;
        xSemaphoreGive(s_rx);
    }
}

static void tx_task(void *arg);

/* Linux numbers serial ports in the order they come, and the emulator only
 * knows the number. A Linux that starts after us takes the order of the hub's
 * sockets. So when it has seen us we leave the bus and come back: the
 * OMEGA-Floppy does the same and is away until 7 s, so the first number is
 * free for us. Not at once: a real Greaseweazle on the same hub, still to be
 * numbered, would get the number we leave. */
static void number_task(void *arg)
{
    while (!tud_mounted()) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    vTaskDelay(pdMS_TO_TICKS(3000));
    if (!s_loader) {
        tud_disconnect();
        vTaskDelay(pdMS_TO_TICKS(RETURN_MS));
        if (!s_loader) {
            tud_connect();
        }
    }
    vTaskDelete(NULL);
}

/* Our own description of the device, because the library has none for a serial
 * port and a network card together. The serial port comes first, as it always
 * was. A Linux without the driver for the card just leaves that part alone. */
enum { ITF_CDC, ITF_CDC_DATA, ITF_NET, ITF_NET_DATA, ITF_COUNT };
enum { STR_LANG, STR_MAKER, STR_PRODUCT, STR_SERIAL, STR_CDC, STR_NET, STR_MAC, STR_COUNT };

#if CONFIG_TINYUSB_NET_MODE_NCM
#define NET_LEN TUD_CDC_NCM_DESC_LEN
#else
#define NET_LEN TUD_CDC_ECM_DESC_LEN
#endif
#define CONFIG_LEN (TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN + NET_LEN)
static const uint8_t s_config[] = {
    TUD_CONFIG_DESCRIPTOR(1, ITF_COUNT, 0, CONFIG_LEN, 0, 500),
    TUD_CDC_DESCRIPTOR(ITF_CDC, STR_CDC, 0x81, 8, 0x02, 0x82, 64),
#if CONFIG_TINYUSB_NET_MODE_NCM      /* the same card for Windows, to test on a PC */
    TUD_CDC_NCM_DESCRIPTOR(ITF_NET, STR_NET, STR_MAC, 0x83, 64, 0x04, 0x84, 64, CFG_TUD_NET_MTU),
#else
    TUD_CDC_ECM_DESCRIPTOR(ITF_NET, STR_NET, STR_MAC, 0x83, 64, 0x04, 0x84, 64, CFG_TUD_NET_MTU),
#endif
};

static void on_usb(tinyusb_event_t *event, void *arg)
{
    usb_ethernet_reset();
}

esp_err_t serial_transport_init(void)
{
    s_rx = xSemaphoreCreateBinary();
    s_tx = xStreamBufferCreate(TX_QUEUE_SIZE, 1);
    if (!s_rx || !s_tx || xTaskCreate(tx_task, "ppp_tx", 3072, NULL, 9, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    int64_t left = ATTACH_MS - esp_timer_get_time() / 1000;
    if (left > 0) {
        vTaskDelay(pdMS_TO_TICKS(left));
    }
    ESP_ERROR_CHECK(usb_ethernet_init());
    static const char *strings[STR_COUNT] = {
        [STR_LANG]    = "\x09\x04",       /* English */
        [STR_MAKER]   = CONFIG_TINYUSB_DESC_MANUFACTURER_STRING,
        [STR_PRODUCT] = CONFIG_TINYUSB_DESC_PRODUCT_STRING,
        [STR_SERIAL]  = NULL,             /* the library fills in the chip's number */
        [STR_CDC]     = CONFIG_TINYUSB_DESC_CDC_STRING,
        [STR_NET]     = "OMEGA Network",
    };
    strings[STR_MAC] = usb_ethernet_mac_string();
    tinyusb_config_t cfg = TINYUSB_DEFAULT_CONFIG(on_usb);
    cfg.descriptor.full_speed_config = s_config;
    cfg.descriptor.string = strings;
    cfg.descriptor.string_count = STR_COUNT;
    const tinyusb_config_cdcacm_t acm = {
        .cdc_port = TINYUSB_CDC_ACM_0,
        .callback_rx = on_rx,
        .callback_line_state_changed = on_line_state,
        .callback_line_coding_changed = on_line_coding,
    };
    ESP_ERROR_CHECK(tinyusb_cdcacm_init(&acm));
    ESP_ERROR_CHECK(tinyusb_driver_install(&cfg));
    if (xTaskCreate(number_task, "number", 2560, NULL, 5, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    ESP_LOGI(TAG, "PPP on native USB (CDC-ACM)");
    return ESP_OK;
}

bool serial_transport_host_connected(void)
{
    return tud_mounted();
}

/* PPP writes from the TCP/IP task. That task must never wait for the Amiga:
 * while it waits it hears nothing, not even the acknowledgements, and downloads
 * come to a halt. So a write only puts the bytes in a queue, and a task of its
 * own hands them over at the speed the Amiga reads. */
#define FRAME_MAX       3100            /* 1500 bytes with everything escaped */
#define PPP_FLAG        0x7e            /* ends every frame, never inside one */


/* How fast to send. When the Amiga says XOFF, thousands of bytes are already on
 * their way in the buffers of USB, Linux and the emulator, and its own buffer
 * overflows: lost packets, and seconds of silence in a stream. So stay just
 * below what it can take: slower after every XOFF, then slowly faster again.
 * Never faster than the line, because what does not fit piles up on the way. */
#define RATE_MIN        2500            /* bytes per second */
#define RATE_STEP       300             /* faster by this, every second */
#define RATE_CREEP      40              /* and by this near the speed that was too much */

static uint32_t line_rate(void)
{
    uint32_t baud = g_status.baud;
    return (baud >= 57600 ? baud : 115200) / 10;
}

static void tx_task(void *arg)
{
    static uint8_t buf[512];
    uint32_t rate = line_rate() * 6 / 10, xoffs = 0, known = line_rate();
    int64_t last = esp_timer_get_time(), cut = 0, up = last;
    float budget = 0;
    for (;;) {
        size_t n = xStreamBufferReceive(s_tx, buf, sizeof(buf), pdMS_TO_TICKS(100));
        size_t done = 0;
        int64_t held = 0;
        while (done < n && !s_tx_flush && tud_mounted()) {
            int64_t now = esp_timer_get_time();
            if (g_status.xoff_count != xoffs) {
                xoffs = g_status.xoff_count;
                up = now;
                if (now - cut > 500000) {       /* one cut for one overflow */
                    cut = now;
                    known = rate * 85 / 100;
                    rate = rate * 7 / 10;
                }
            } else if (now - up > 1000000) {
                up = now;
                rate += rate < known ? RATE_STEP : RATE_CREEP;
            }
            if (rate > line_rate()) {
                rate = line_rate();
            } else if (rate < RATE_MIN) {
                rate = RATE_MIN;
            }
            g_status.rate = rate;
            budget += (float)rate * (now - last) / 1e6f;
            last = now;
            float most = rate / 40.0f + 32;     /* what fits in 25 ms */
            if (budget > most) {
                budget = most;
            }
            /* Honour XOFF from the Amiga's serial.device. On a real UART the
             * S3 hardware does this; on USB we have to. Never wait forever: a
             * lost XON must not wedge the link. */
            if (g_status.xoff) {
                held = held ? held : now;
                if (now - held < (int64_t)XOFF_MAX_MS * 1000) {
                    budget = 0;
                    vTaskDelay(pdMS_TO_TICKS(10));
                    continue;
                }
            } else {
                held = 0;
            }
            size_t want = n - done < (size_t)budget ? n - done : (size_t)budget;
            size_t w = want ? tinyusb_cdcacm_write_queue(TINYUSB_CDC_ACM_0, buf + done, want) : 0;
            if (w) {
                tinyusb_cdcacm_write_flush(TINYUSB_CDC_ACM_0, 0);
                done += w;
                budget -= w;
            }
            if (done < n) {
                vTaskDelay(pdMS_TO_TICKS(10));
            }
        }
        g_status.usb_tx_bytes += done;
        g_status.usb_tx_dropped += n - done;
        if (s_tx_flush) {           /* the port was opened: start clean */
            while (xStreamBufferReceive(s_tx, buf, sizeof(buf), 0) > 0) {}
            tud_cdc_n_write_clear(0);
            known = line_rate();
            rate = known * 6 / 10;
            s_tx_flush = false;
        }
    }
}

/* Called from one task only. Takes a frame as a whole or not at all: half a
 * frame costs the Amiga time and is of no use to it. */
int serial_transport_write(const uint8_t *data, size_t len)
{
    static bool in_frame, skip;
    if (!len) {
        return 0;
    }
    size_t space = xStreamBufferSpacesAvailable(s_tx);
    if (!in_frame) {
        skip = !tud_mounted() || space < FRAME_MAX;
    } else if (!skip && space < len + 1) {
        skip = true;                                    /* cannot happen, but then */
        xStreamBufferSend(s_tx, &(uint8_t){PPP_FLAG}, 1, 0);   /* close the half frame */
    }
    if (skip) {
        g_status.usb_tx_dropped += len;
    } else {
        xStreamBufferSend(s_tx, data, len, 0);
    }
    in_frame = data[len - 1] != PPP_FLAG;
    return (int)len;
}

static int transport_read(uint8_t *buf, size_t cap, TickType_t wait)
{
    size_t n = 0;
    if (s_loader) {
        to_loader();
    }
    if (tinyusb_cdcacm_read(TINYUSB_CDC_ACM_0, buf, cap, &n) == ESP_OK && n) {
        return (int)n;
    }
    xSemaphoreTake(s_rx, wait);
    return 0;
}

/* Strip XON/XOFF out of the stream and track them. Inside PPP frames these
 * bytes are always escaped (our LCP asks for ACCM 0x000A0000, and before LCP
 * the default ACCM escapes every control byte), so a raw 0x11/0x13 can only
 * be flow control. */
static size_t filter_flow_control(uint8_t *buf, size_t n)
{
    size_t out = 0;
    for (size_t i = 0; i < n; i++) {
        if (buf[i] == XOFF) {
            g_status.xoff = true;
            g_status.xoff_count++;
        } else if (buf[i] == XON) {
            g_status.xoff = false;
        } else {
            buf[out++] = buf[i];
        }
    }
    return out;
}

#else
/* ------------------------------------------------------------------------ */
/* UART to a USB bridge chip (upstream thea1200_esp_wifi behaviour)         */
/* ------------------------------------------------------------------------ */

#define PPP_UART        (CONFIG_THEA_UART_NUM)
#define XOFF_THRESH     100
#define XON_THRESH      20

esp_err_t serial_transport_init(void)
{
    const uart_config_t cfg = {
        .baud_rate  = CONFIG_THEA_UART_BAUD,
        .data_bits  = UART_DATA_8_BITS,
        .parity     = UART_PARITY_DISABLE,
        .stop_bits  = UART_STOP_BITS_1,
        .flow_ctrl  = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    ESP_ERROR_CHECK(uart_driver_install(PPP_UART, RX_RING_SIZE, TX_RING_SIZE,
                                        0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(PPP_UART, &cfg));
#if (CONFIG_THEA_UART_TX_GPIO >= 0) && (CONFIG_THEA_UART_RX_GPIO >= 0)
    ESP_ERROR_CHECK(uart_set_pin(PPP_UART, CONFIG_THEA_UART_TX_GPIO,
                                 CONFIG_THEA_UART_RX_GPIO,
                                 UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
#endif
    ESP_ERROR_CHECK(uart_set_hw_flow_ctrl(PPP_UART, UART_HW_FLOWCTRL_DISABLE, 0));
    ESP_ERROR_CHECK(uart_set_sw_flow_ctrl(PPP_UART, true, XON_THRESH, XOFF_THRESH));
    ESP_LOGI(TAG, "PPP on UART%d: %d 8N1, SW XON/XOFF", PPP_UART,
             CONFIG_THEA_UART_BAUD);
    return ESP_OK;
}

bool serial_transport_host_connected(void)
{
    return true;
}

int serial_transport_write(const uint8_t *data, size_t len)
{
    int w = uart_write_bytes(PPP_UART, (const char *)data, len);
    if (w > 0) {
        g_status.usb_tx_bytes += (uint32_t)w;
    }
    return w;
}

static int transport_read(uint8_t *buf, size_t cap, TickType_t wait)
{
    return uart_read_bytes(PPP_UART, buf, cap, wait);
}

static size_t filter_flow_control(uint8_t *buf, size_t n)
{
    return n;   /* the UART hardware already consumed XON/XOFF */
}
#endif

static void rx_task(void *arg)
{
    uint8_t *buf = malloc(RX_CHUNK);
    if (!buf) {
        ESP_LOGE(TAG, "RX buffer alloc failed");
        vTaskDelete(NULL);
        return;
    }
    for (;;) {
        int n = transport_read(buf, RX_CHUNK, pdMS_TO_TICKS(20));
        if (n <= 0) {
            continue;
        }
        g_status.usb_rx_bytes += (uint32_t)n;
        g_status.last_rx_us = esp_timer_get_time();
        status_rx_record(buf, (size_t)n);
        size_t m = filter_flow_control(buf, (size_t)n);
        if (m > 0 && s_cb) {
            s_cb(buf, m, s_cb_ctx);
        }
    }
}

esp_err_t serial_transport_start(serial_rx_cb_t cb, void *ctx)
{
    s_cb = cb;
    s_cb_ctx = ctx;
    if (xTaskCreate(rx_task, "ppp_rx", 4096, NULL, 10, NULL) != pdPASS) {
        return ESP_FAIL;
    }
    return ESP_OK;
}
