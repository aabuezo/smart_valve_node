#pragma once

#include "mqtt_client.h"
#include <functional>
#include <string>
#include <string_view>

class MqttClient {
public:
    using CommandCallback = std::function<void(std::string_view topic, std::string_view payload)>;

    MqttClient(std::string brokerUri, std::string deviceId);
    ~MqttClient();

    void init(CommandCallback onCommand);
    void publishTelemetry(std::string_view jsonPayload);
    bool isConnected() const { return connected_; }

private:
    static void eventHandler(void* handlerArgs, esp_event_base_t base, int32_t eventId, void* eventData);
    void handleEvent(esp_mqtt_event_handle_t event);

    std::string brokerUri_;
    std::string deviceId_;
    std::string topicStatus_;
    std::string topicTelemetry_;
    std::string topicCmd_;

    esp_mqtt_client_handle_t client_{nullptr};
    CommandCallback onCommand_;
    bool connected_{false};
};
