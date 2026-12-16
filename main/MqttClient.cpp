#include "MqttClient.hpp"
#include "esp_log.h"

static const char* TAG = "MqttClient";

MqttClient::MqttClient(std::string brokerUri, std::string deviceId)
    : brokerUri_(std::move(brokerUri)),
      deviceId_(std::move(deviceId)),
      topicStatus_("devices/" + deviceId_ + "/status"),
      topicTelemetry_("devices/" + deviceId_ + "/telemetry"),
      topicCmd_("devices/" + deviceId_ + "/cmd") {}

MqttClient::~MqttClient() {
    if (client_) {
        esp_mqtt_client_stop(client_);
        esp_mqtt_client_destroy(client_);
    }
}

void MqttClient::init(CommandCallback onCommand) {
    onCommand_ = std::move(onCommand);
    static const std::string lwtPayload = R"({"state":"offline","reason":"unexpected_disconnect"})";

    esp_mqtt_client_config_t mqttCfg = {};
    mqttCfg.broker.address.uri = brokerUri_.c_str();
    mqttCfg.credentials.client_id = deviceId_.c_str();
    mqttCfg.session.keepalive = 15;

    // Configuración de Last Will & Testament (LWT)
    mqttCfg.session.last_will.topic = topicStatus_.c_str();
    mqttCfg.session.last_will.msg = lwtPayload.c_str();
    mqttCfg.session.last_will.msg_len = static_cast<int>(lwtPayload.size());
    mqttCfg.session.last_will.qos = 1;
    mqttCfg.session.last_will.retain = 1;

    client_ = esp_mqtt_client_init(&mqttCfg);
    esp_mqtt_client_register_event(client_, MQTT_EVENT_ANY, &MqttClient::eventHandler, this);
    esp_mqtt_client_start(client_);
}

void MqttClient::publishTelemetry(std::string_view jsonPayload) {
    if (!connected_ || !client_) return;
    esp_mqtt_client_publish(
        client_,
        topicTelemetry_.c_str(),
        jsonPayload.data(),
        static_cast<int>(jsonPayload.size()),
        0, // QoS 0 para telemetría periódica
        0  // No retain
    );
}

void MqttClient::eventHandler(void* handlerArgs, esp_event_base_t, int32_t, void* eventData) {
    auto* self = static_cast<MqttClient*>(handlerArgs);
    auto* event = static_cast<esp_mqtt_event_handle_t>(eventData);
    self->handleEvent(event);
}

void MqttClient::handleEvent(esp_mqtt_event_handle_t event) {
    switch (event->event_id) {
        case MQTT_EVENT_CONNECTED: {
            ESP_LOGI(TAG, "Conectado al broker MQTT");
            connected_ = true;
            const char* onlineMsg = R"({"state":"online"})";
            esp_mqtt_client_publish(client_, topicStatus_.c_str(), onlineMsg, 0, 1, 1);
            esp_mqtt_client_subscribe(client_, topicCmd_.c_str(), 1);
            break;
        }
        case MQTT_EVENT_DISCONNECTED:
            ESP_LOGW(TAG, "Desconectado del broker MQTT");
            connected_ = false;
            break;

        case MQTT_EVENT_DATA: {
            std::string_view topic(event->topic, event->topic_len);
            std::string_view payload(event->data, event->data_len);
            if (onCommand_) {
                onCommand_(topic, payload);
            }
            break;
        }
        default:
            break;
    }
}
