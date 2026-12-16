# Smart Valve Node

Firmware para un nodo de válvula basado en **ESP32-C6**, escrito en C++ con [ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/latest/esp32c6/), y tests de integración MQTT escritos en Python.

El dispositivo se conecta a una red Wi-Fi, publica su estado y telemetría en MQTT, y recibe comandos para abrir o cerrar la válvula. La lectura real del BME280 y del caudalímetro todavía está prevista: actualmente la telemetría usa valores de ejemplo (`flow_lpm: 0.0` y `temp_c: 23.5`).

## Características

- Target configurado: `esp32c6`.
- Wi-Fi en modo estación (STA).
- Cliente MQTT basado en el componente `espressif/mqtt`.
- Estado `online` retenido al conectar.
- Last Will and Testament (LWT) `offline` retenido ante una desconexión inesperada.
- Telemetría JSON cada 5 segundos.
- Tarea FreeRTOS independiente para la telemetría.
- Tests Python que verifican estado retenido, LWT y entrega de comandos QoS 1.

## Arquitectura

```text
ESP32-C6
  ├─ Wi-Fi STA
  ├─ MqttClient
  │    ├─ status:     devices/<device_id>/status
  │    ├─ telemetry:  devices/<device_id>/telemetry
  │    └─ commands:   devices/<device_id>/cmd
  └─ TelemetryTask (FreeRTOS, cada 5 s)

Python + pytest ── MQTT ── Mosquitto (Docker)
```

| Archivo | Función |
| --- | --- |
| `main/main.cpp` | Inicialización de NVS/Wi-Fi, recepción de comandos y tarea de telemetría. |
| `main/MqttClient.cpp` / `main/MqttClient.hpp` | Conexión MQTT, tópicos, estado retenido y LWT. |
| `main/RtosTask.hpp` | Abstracción mínima para tareas FreeRTOS. |
| `main/Kconfig.projbuild` | Opciones de SSID, contraseña, broker e ID del dispositivo. |
| `tests/test_mqtt_protocol.py` | Tests de integración MQTT con `pytest` y `paho-mqtt`. |
| `mqtt-lab/` | Broker Mosquitto local para desarrollo y tests. |

## Requisitos

- ESP-IDF instalado y activado, con soporte para ESP32-C6.
- Python 3.10 o posterior.
- Docker y Docker Compose.
- Una placa ESP32-C6 y un puerto serie para flashear y monitorizar.

Las dependencias Python están fijadas en `requirements.txt`. El proyecto ya incluye un entorno local `.venv` en algunas instalaciones, pero no es necesario versionarlo ni reutilizarlo.

## Configuración del firmware

Las opciones se configuran mediante `menuconfig`:

```bash
idf.py set-target esp32c6
idf.py menuconfig
```

En `Smart Valve Configuration` se pueden definir:

| Opción | Valor por defecto |
| --- | --- |
| `APP_WIFI_SSID` | `MiRedWiFi` |
| `APP_WIFI_PASSWORD` | `MiClave123` |
| `APP_MQTT_BROKER_URI` | `mqtt://192.168.1.50:1883` |
| `APP_DEVICE_ID` | `esp32c6_valve_01` |

Para un broker Mosquitto ejecutándose en el mismo ordenador, la placa no debe usar `localhost`: debe usar la dirección IP accesible del ordenador en la red Wi-Fi, por ejemplo `mqtt://192.168.1.50:1883`.

No publiques credenciales reales en `sdkconfig` ni en el repositorio. Usa una configuración local y revisa los cambios antes de compartirlos.

## Compilar, grabar y monitorizar

Con el entorno de ESP-IDF activado:

```bash
idf.py set-target esp32c6
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor
```

`idf.py build` genera los artefactos en `build/`, incluido el firmware
principal `build/smart_valve_node.bin`, el bootloader
`build/bootloader/bootloader.bin` y la tabla de particiones
`build/partition_table/partition-table.bin`. El comando `flash` usa esos
artefactos automáticamente; no es necesario copiar el `.bin` al repositorio.

Reemplaza `/dev/ttyUSB0` por el puerto de la placa. Si sólo necesitas generar
el `.bin` sin flashear:

```bash
idf.py build
ls -lh build/smart_valve_node.bin
```

Para limpiar la configuración y la compilación:

```bash
idf.py fullclean
idf.py reconfigure
```

Al iniciar, el firmware inicializa NVS, conecta el ESP32 a Wi-Fi y arranca el cliente MQTT. Al conectarse al broker:

1. Publica `{"state":"online"}` en el tópico de estado con QoS 1 y retain.
2. Se suscribe al tópico de comandos con QoS 1.
3. Publica telemetría cada 5 segundos con QoS 0 y sin retain.

## Protocolo MQTT

Todos los tópicos usan el identificador configurado en `APP_DEVICE_ID`:

| Dirección | Tópico | QoS | Retain | Ejemplo |
| --- | --- | ---: | :---: | --- |
| ESP32 → broker | `devices/<id>/status` | 1 | sí | `{"state":"online"}` |
| ESP32 → broker | `devices/<id>/status` (LWT) | 1 | sí | `{"state":"offline","reason":"unexpected_disconnect"}` |
| ESP32 → broker | `devices/<id>/telemetry` | 0 | no | `{"flow_lpm":0.0,"temp_c":23.5,"valve":"closed"}` |
| controlador → ESP32 | `devices/<id>/cmd` | 1 | no | `OPEN` o `CLOSE` |

Los comandos que contienen `OPEN` o `CLOSE` actualizan el estado lógico de la válvula que se incluye en la siguiente telemetría. En el estado actual no se acciona todavía un GPIO físico.

Ejemplo con `mosquitto_pub` y `mosquitto_sub`:

```bash
mosquitto_sub -h 192.168.1.50 -t 'devices/esp32c6_valve_01/#' -v
mosquitto_pub -h 192.168.1.50 -t devices/esp32c6_valve_01/cmd -q 1 -m OPEN
```

## Broker local para desarrollo

El laboratorio levanta Mosquitto en el puerto `1883` y permite conexiones anónimas únicamente para desarrollo local:

```bash
docker compose -f mqtt-lab/docker-compose.yml up -d
docker compose -f mqtt-lab/docker-compose.yml logs -f mosquitto
```

Para detenerlo:

```bash
docker compose -f mqtt-lab/docker-compose.yml down
```

Los tests Python usan `localhost:1883`, por lo que el broker debe estar disponible en esa dirección.

## Tests Python

Crear un entorno virtual e instalar las dependencias:

```bash
python3 -m venv .venv
source .venv/bin/activate
python -m pip install -r requirements.txt
```

Con Mosquitto levantado, ejecutar:

```bash
pytest -q tests/
```

Los tests comprueban:

- recepción en vivo y recepción tardía del estado `online` retenido;
- publicación del LWT `offline` después de una caída abrupta del socket;
- entrega del comando `OPEN` con QoS 1.

Estos tests validan el protocolo MQTT contra el broker local; no reemplazan una prueba física del firmware, de la placa, del cableado ni de los sensores.

## Desarrollo

Para revisar el estilo y detectar errores Python:

```bash
ruff check tests/
```

Los componentes gestionados por ESP-IDF se encuentran en `managed_components/`. No edites esos archivos para cambiar el firmware: las dependencias se declaran en `main/idf_component.yml` y se fijan mediante `dependencies.lock`.

## Estado conocido

- La válvula se representa mediante un estado booleano en memoria.
- No hay persistencia del estado de la válvula tras reiniciar.
- No se implementó todavía la lectura del BME280 ni del sensor de flujo.
- No hay autenticación ni TLS en el broker de desarrollo configurado.

## Licencia

No se ha definido una licencia para este proyecto.
