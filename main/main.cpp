#include "MqttClient.hpp"
#include "RtosTask.hpp"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "nvs_flash.h"
#include <cstdio>

static const char* TAG = "MainApp";

// Clase de lógica de aplicación que corre en su propia tarea FreeRTOS
class TelemetryTask : public RtosTask {
public:
    explicit TelemetryTask(MqttClient& mqtt)
        : RtosTask("telemetry_task", 4096, 5), mqtt_(mqtt) {}

protected:
    void run() override {
        char buffer[128];
        while (true) {
            if (mqtt_.isConnected()) {
                // Aquí luego leeremos el sensor BME280 e interrupciones de flujo
                snprintf(buffer, sizeof(buffer),
                         R"({"flow_lpm":0.0,"temp_c":23.5,"valve":"%s"})",
                         valveOpen_ ? "open" : "closed");

                mqtt_.publishTelemetry(buffer);
                ESP_LOGI(TAG, "Telemetría enviada: %s", buffer);
            }
            vTaskDelay(pdMS_TO_TICKS(5000));
        }
    }

public:
    void setValveState(bool open) { valveOpen_ = open; }

private:
    MqttClient& mqtt_;
    bool valveOpen_{false};
};

// Inicialización básica Wi-Fi Station (STA)
static void wifi_init_sta() {
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    wifi_config_t wifiConfig = {};
    snprintf(reinterpret_cast<char*>(wifiConfig.sta.ssid), sizeof(wifiConfig.sta.ssid), "%s", CONFIG_APP_WIFI_SSID);
    snprintf(reinterpret_cast<char*>(wifiConfig.sta.password), sizeof(wifiConfig.sta.password), "%s", CONFIG_APP_WIFI_PASSWORD);

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifiConfig));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_ERROR_CHECK(esp_wifi_connect());
}

extern "C" void app_main(void) {
    // 1. Inicializar NVS (obligatorio para Wi-Fi y calibración RF)
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // 2. Arrancar Wi-Fi
    wifi_init_sta();

    // 3. Instanciar cliente MQTT y tarea de telemetría (estáticos para evitar fragmentación de heap)
    static MqttClient mqtt(CONFIG_APP_MQTT_BROKER_URI, CONFIG_APP_DEVICE_ID);
    static TelemetryTask telemetryTask(mqtt);

    mqtt.init([&](std::string_view topic, std::string_view payload) {
        ESP_LOGI(TAG, "Comando recibido en %.*s: %.*s",
                 static_cast<int>(topic.size()), topic.data(),
                 static_cast<int>(payload.size()), payload.data());

        if (payload.find("OPEN") != std::string_view::npos) {
            telemetryTask.setValveState(true);
        } else if (payload.find("CLOSE") != std::string_view::npos) {
            telemetryTask.setValveState(false);
        }
    });

    telemetryTask.start();
}
