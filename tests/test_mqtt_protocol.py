import json
import socket
import time
import uuid

import paho.mqtt.client as mqtt
import pytest

BROKER_HOST = "localhost"
BROKER_PORT = 1883


def _make_client(client_id: str) -> mqtt.Client:
    client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id=client_id)
    client.connect(BROKER_HOST, BROKER_PORT, keepalive=5)
    client.loop_start()
    return client


def _stop_client(client: mqtt.Client) -> None:
    client.loop_stop()
    client.disconnect()


def test_retained_online_status_on_connect():
    device_id = f"valve_test_{uuid.uuid4().hex[:8]}"
    status_topic = f"devices/{device_id}/status"

    live_received = []
    live_observer = _make_client(f"obs_live_{uuid.uuid4().hex[:8]}")

    def on_live_message(client, userdata, msg):
        if msg.topic == status_topic:
            live_received.append((json.loads(msg.payload.decode()), msg.retain))

    live_observer.on_message = on_live_message
    live_observer.subscribe(status_topic, qos=1)
    time.sleep(0.2)

    device = _make_client(device_id)
    device.publish(status_topic, json.dumps({"state": "online"}), qos=1, retain=True).wait_for_publish(timeout=2)

    deadline = time.time() + 3.0
    while not live_received and time.time() < deadline:
        time.sleep(0.05)

    assert live_received, "No se recibió el estado online en vivo"
    live_payload, _ = live_received[-1]
    assert live_payload["state"] == "online"

    # Ahora se conecta un observador nuevo DESPUÉS de publicarse el mensaje retenido
    late_received = []
    late_observer = _make_client(f"obs_late_{uuid.uuid4().hex[:8]}")

    def on_late_message(client, userdata, msg):
        if msg.topic == status_topic:
            late_received.append((json.loads(msg.payload.decode()), msg.retain))

    late_observer.on_message = on_late_message
    late_observer.subscribe(status_topic, qos=1)

    deadline = time.time() + 3.0
    while not late_received and time.time() < deadline:
        time.sleep(0.05)

    _stop_client(device)
    _stop_client(live_observer)
    _stop_client(late_observer)

    assert late_received, "No se recibió el estado retenido al suscribirse tarde"
    late_payload, retained = late_received[-1]
    assert late_payload["state"] == "online"
    assert retained is True


def test_lwt_published_after_abrupt_disconnect():
    device_id = f"valve_lwt_{uuid.uuid4().hex[:8]}"
    status_topic = f"devices/{device_id}/status"
    keepalive_sec = 2

    events = []
    observer = _make_client(f"obs_{uuid.uuid4().hex[:8]}")

    def on_message(client, userdata, msg):
        if msg.topic == status_topic:
            events.append(json.loads(msg.payload.decode()))

    observer.on_message = on_message
    observer.subscribe(status_topic, qos=1)
    time.sleep(0.2)

    # Conectamos un cliente y configuramos LWT, luego cerramos el socket sin enviar MQTT DISCONNECT
    dev = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id=device_id)
    lwt_msg = json.dumps({"state": "offline", "reason": "unexpected_disconnect"})
    dev.will_set(status_topic, payload=lwt_msg, qos=1, retain=True)
    dev.connect(BROKER_HOST, BROKER_PORT, keepalive=keepalive_sec)
    dev.loop_start()
    dev.publish(status_topic, json.dumps({"state": "online"}), qos=1, retain=True).wait_for_publish(timeout=2)
    time.sleep(0.2)

    # Forzar caída abrupta del socket TCP sin paquete MQTT DISCONNECT
    dev.loop_stop()
    if dev._sock is not None:
        dev._sock.close()

    # El broker detecta timeout ~1.5x keepalive
    deadline = time.time() + keepalive_sec * 2.5 + 1.0
    offline_seen = False
    while time.time() < deadline:
        if any(e.get("state") == "offline" for e in events):
            offline_seen = True
            break
        time.sleep(0.1)

    _stop_client(observer)
    assert offline_seen, f"No se disparó LWT offline. Eventos recibidos: {events}"


def test_command_qos1_delivery():
    device_id = f"valve_cmd_{uuid.uuid4().hex[:8]}"
    cmd_topic = f"devices/{device_id}/cmd"

    received_cmds = []
    device = _make_client(device_id)

    def on_message(client, userdata, msg):
        if msg.topic == cmd_topic:
            received_cmds.append(msg.payload.decode())

    device.on_message = on_message
    device.subscribe(cmd_topic, qos=1)
    time.sleep(0.2)

    controller = _make_client(f"ctrl_{uuid.uuid4().hex[:8]}")
    info = controller.publish(cmd_topic, "OPEN", qos=1, retain=False)
    info.wait_for_publish(timeout=2)

    deadline = time.time() + 3.0
    while not received_cmds and time.time() < deadline:
        time.sleep(0.05)

    _stop_client(controller)
    _stop_client(device)

    assert received_cmds == ["OPEN"]
