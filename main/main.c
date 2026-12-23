/* OMEGA PPP Modem: Wi-Fi for TheA1200 over the ESP32-S3's native USB.
 *
 * The THEA1200 runs MiamiDX on serial.device; amiberry maps that to
 * /dev/ttyACM0, which is this board's own USB port. We answer PPP
 * there and NAT the Amiga's traffic onto Wi-Fi. A setup AP with a status
 * page replaces the USB log, which can no longer share the PPP port.
 *
 * Built on thea1200_esp_wifi by DIYTechnologist (MIT); see README.md. */
#include "mdns.h"
#include "sdkconfig.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_netif.h"
#include "esp_event.h"

#include "configuration.h"
#include "serial_transport.h"
#include "wifi_manager.h"
#include "ppp_server.h"
#include "web_portal.h"
#include "status.h"

static const char *TAG = "main";

void app_main(void)
{
    serial_transport_early();
    status_log_init();
    esp_log_level_set("wifi", ESP_LOG_WARN);   /* some routers fill the log with channel news */

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ESP_ERROR_CHECK(nvs_flash_init());
    }

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    wifi_credentials_t creds;
    configuration_load_wifi(&creds);
    ESP_ERROR_CHECK(wifi_manager_start(&creds));
    web_portal_start();
    if (mdns_init() == ESP_OK) {            /* http://omega-modem.local */
        mdns_hostname_set("omega-modem");
        mdns_service_add(NULL, "_http", "_tcp", 80, NULL, 0);
    }

    ESP_ERROR_CHECK(serial_transport_init());
    ESP_ERROR_CHECK(ppp_server_start());
    status_led_start();

    ESP_LOGI(TAG, "OMEGA PPP Modem running");
}
