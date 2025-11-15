// ----- Start RECEIVER --------
// #include <string.h>
// #include "esp_wifi.h"
// #include "esp_now.h"
// #include "esp_log.h"
// #include "esp_event.h"
// #include "nvs_flash.h"

// static const char *TAG = "ESP_NOW_RECEIVER";
// typedef struct struct_message {
//   int id;
//   float temperature;
//   float humidity;
// } struct_message;

// struct_message incomingData;
// // Callback when data is received
// void on_data_recv(const uint8_t *mac_addr, const uint8_t *incomingDataBytes, int len) {
//     char mac_str[18];
//     memcpy(&incomingData, incomingDataBytes, sizeof(incomingData));

//     snprintf(mac_str, sizeof(mac_str),
//              "%02X:%02X:%02X:%02X:%02X:%02X",
//              mac_addr[0], mac_addr[1], mac_addr[2],
//              mac_addr[3], mac_addr[4], mac_addr[5]);
//     ESP_LOGI(TAG, "Received from  ID=%d Temp=%.1f°C Hum=%.1f%%", incomingData.id, incomingData.temperature, incomingData.humidity);
// }

// void app_main(void) {
//     // Init NVS (needed for WiFi)
//     ESP_ERROR_CHECK(nvs_flash_init());
//     ESP_ERROR_CHECK(esp_netif_init());
//     ESP_ERROR_CHECK(esp_event_loop_create_default());

//     // Init WiFi in STA mode
//     wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
//     ESP_ERROR_CHECK(esp_wifi_init(&cfg));
//     ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
//     ESP_ERROR_CHECK(esp_wifi_start());

//     // Init ESP-NOW
//     ESP_ERROR_CHECK(esp_now_init());
//     esp_now_register_recv_cb(on_data_recv);

//     ESP_LOGI(TAG, "ESP-NOW Receiver ready");
// }
// ----- END RECEIVER --------

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_now.h"
#include "esp_wifi.h"
#include "nvs_flash.h"
#include "dht.h" // From esp-idf-lib

#define SENSOR_TYPE DHT_TYPE_DHT11
#define SENSOR_GPIO 4 // GPIO for DHT11 data pin

// Replace with your receiver ESP32's Wi-Fi MAC address
uint8_t receiver_mac[] = {0x20, 0xe7, 0xc8, 0x59, 0x73, 0xf8};

static const char *TAG = "ESP_NOW_DHT";

// Structure for sending data
typedef struct struct_message
{
    int id;
    float temperature;
    float humidity;
} struct_message;

struct_message msg;

// === ESP-NOW callback ===
void OnDataSent(const uint8_t *mac_addr, esp_now_send_status_t status)
{
    ESP_LOGI(TAG, "Send Status: %s", status == ESP_NOW_SEND_SUCCESS ? "Success" : "Fail");
}

// === Task to read DHT11 and send via ESP-NOW ===
void dht_task(void *pvParameters)
{
    int counter = 0;

    while (1)
    {
        float temperature = 0, humidity = 0;

        if (dht_read_float_data(SENSOR_TYPE, SENSOR_GPIO, &humidity, &temperature) == ESP_OK)
        {
            msg.id = counter++;
            msg.temperature = temperature;
            msg.humidity = humidity;

            esp_err_t result = esp_now_send(receiver_mac, (uint8_t *)&msg, sizeof(msg));
            if (result == ESP_OK)
            {
                ESP_LOGI(TAG, "Sent -> ID=%d Temp=%.1f°C Hum=%.1f%%",
                         msg.id, msg.temperature, msg.humidity);
            }
            else
            {
                ESP_LOGE(TAG, "Error sending ESP-NOW packet");
            }
        }
        else
        {
            ESP_LOGE(TAG, "Failed to read data from DHT11");
        }

        vTaskDelay(pdMS_TO_TICKS(9000)); // every 9 seconds
    }
}

void app_main(void)
{
    // Initialize NVS
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    // Initialize Wi-Fi in station mode
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_ERROR_CHECK(esp_wifi_set_channel(12, WIFI_SECOND_CHAN_NONE));
    // Initialize ESP-NOW
    ESP_ERROR_CHECK(esp_now_init());
    esp_now_register_send_cb(OnDataSent);


    uint8_t channel;
    wifi_second_chan_t second;
    esp_wifi_get_channel(&channel, &second);
    ESP_LOGI("WiFi", "📡 Sender is on channel: %d", channel);

    // Add peer (receiver)
    esp_now_peer_info_t peerInfo = {};
    memcpy(peerInfo.peer_addr, receiver_mac, 6);
    peerInfo.channel = 0;
    peerInfo.encrypt = false;
    ESP_ERROR_CHECK(esp_now_add_peer(&peerInfo));

    // Create DHT task
    xTaskCreate(dht_task, "dht_task", 4096, NULL, 5, NULL);
}
