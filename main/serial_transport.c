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
#include "tinyusb.h"
#include "tinyusb_default_config.h"
#include "tinyusb_cdc_acm.h"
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

/* How long a write may wait while the host is not draining the endpoint, and
 * how long an XOFF from the Amiga may hold us before we carry on anyway. */
#define TX_WAIT_MS      50
#define XOFF_MAX_MS     2000
/* When to appear on the bus, counted from power up. An OMEGA-Floppy on the same
 * TheA1200 comes at 4 s, so that the modem always gets the lowest number. */
#define ATTACH_MS       1500
/* A baud rate no Amiga program uses: into the loader, to flash without BOOT. */
#define LOADER_BAUD     1234

static SemaphoreHandle_t s_rx;
static volatile bool     s_loader;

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
        tud_cdc_n_write_clear(0);   /* opened: nothing of a session before */
        g_status.xoff = false;
    }
    was = dtr;
}

static void on_line_coding(int itf, cdcacm_event_t *event)
{
    if (event->line_coding_changed_data.p_line_coding->bit_rate == LOADER_BAUD) {
        s_loader = true;
        xSemaphoreGive(s_rx);
    }
}

esp_err_t serial_transport_init(void)
{
    s_rx = xSemaphoreCreateBinary();
    int64_t left = ATTACH_MS - esp_timer_get_time() / 1000;
    if (left > 0) {
        vTaskDelay(pdMS_TO_TICKS(left));
    }
    const tinyusb_config_t cfg = TINYUSB_DEFAULT_CONFIG();
    const tinyusb_config_cdcacm_t acm = {
        .cdc_port = TINYUSB_CDC_ACM_0,
        .callback_rx = on_rx,
        .callback_line_state_changed = on_line_state,
        .callback_line_coding_changed = on_line_coding,
    };
    ESP_ERROR_CHECK(tinyusb_cdcacm_init(&acm));
    ESP_ERROR_CHECK(tinyusb_driver_install(&cfg));
    ESP_LOGI(TAG, "PPP on native USB (CDC-ACM)");
    return ESP_OK;
}

bool serial_transport_host_connected(void)
{
    return tud_mounted();
}

int serial_transport_write(const uint8_t *data, size_t len)
{
    if (!tud_mounted()) {
        g_status.usb_tx_dropped += len;
        return 0;
    }

    /* Honour XOFF from the Amiga's serial.device. On a real UART the S3
     * hardware does this; on USB we have to. Never wait forever: a lost XON
     * must not wedge the link. */
    int64_t until = esp_timer_get_time() + (int64_t)XOFF_MAX_MS * 1000;
    while (g_status.xoff && esp_timer_get_time() < until) {
        vTaskDelay(pdMS_TO_TICKS(2));
    }

    size_t done = 0;
    until = esp_timer_get_time() + TX_WAIT_MS * 1000;
    while (done < len) {
        size_t w = tinyusb_cdcacm_write_queue(TINYUSB_CDC_ACM_0, data + done, len - done);
        tinyusb_cdcacm_write_flush(TINYUSB_CDC_ACM_0, 0);
        done += w;
        if (w) {
            until = esp_timer_get_time() + TX_WAIT_MS * 1000;
        } else if (esp_timer_get_time() > until) {
            break;      /* host stopped reading: drop the rest */
        } else {
            vTaskDelay(1);
        }
    }
    g_status.usb_tx_bytes += done;
    g_status.usb_tx_dropped += len - done;
    return (int)done;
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
