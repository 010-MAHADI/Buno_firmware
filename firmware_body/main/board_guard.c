#include "board_guard.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>
#include "esp_log.h"
#include "esp_mac.h"
#include "sdkconfig.h"

static const char *TAG = "buno_guard";

bool buno_board_guard_check(const char *role_name, char *mac_out, size_t mac_out_len) {
    uint8_t mac[6] = {0};
    esp_err_t err = esp_read_mac(mac, ESP_MAC_WIFI_STA);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to read base MAC: %s", esp_err_to_name(err));
        return false;
    }

    char mac_str[18];
    snprintf(mac_str, sizeof(mac_str), "%02X:%02X:%02X:%02X:%02X:%02X",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

    if (mac_out != NULL && mac_out_len >= sizeof(mac_str)) {
        memcpy(mac_out, mac_str, sizeof(mac_str));
    }

    ESP_LOGI(TAG, "BUNO_ROLE=%s MAC=%s", role_name, mac_str);

#if !CONFIG_BUNO_ALLOW_ANY_BOARD
    const char *expected = CONFIG_BUNO_EXPECTED_MAC;
    if (expected == NULL || expected[0] == '\0') {
        ESP_LOGE(TAG, "WRONG BOARD: CONFIG_BUNO_EXPECTED_MAC is empty and ALLOW_ANY_BOARD is off");
        return false;
    }
    if (strcasecmp(mac_str, expected) != 0) {
        ESP_LOGE(TAG, "WRONG BOARD: expected %s but running on %s", expected, mac_str);
        return false;
    }
#else
    if (CONFIG_BUNO_EXPECTED_MAC[0] != '\0' && strcasecmp(mac_str, CONFIG_BUNO_EXPECTED_MAC) != 0) {
        ESP_LOGW(TAG, "MAC mismatch (%s != %s), bypassed by CONFIG_BUNO_ALLOW_ANY_BOARD",
                 mac_str, CONFIG_BUNO_EXPECTED_MAC);
    }
#endif

    return true;
}
