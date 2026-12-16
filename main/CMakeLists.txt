idf_component_register(
    SRCS "main.cpp" "MqttClient.cpp"
    INCLUDE_DIRS "."
    REQUIRES mqtt esp_wifi esp_event nvs_flash esp_netif
)

target_compile_options(${COMPONENT_LIB} PRIVATE -std=gnu++20 -Wall -Wextra -Werror=return-type)
