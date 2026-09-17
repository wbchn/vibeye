import shutil
import socket
import subprocess
import time

import pytest

from vibeye_agent.mqtt_out import Publisher


pytestmark = pytest.mark.skipif(shutil.which("mosquitto") is None, reason="mosquitto is not installed")


def _port():
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


def test_private_broker_v2_retained_snapshot_and_availability():
    import paho.mqtt.client as mqtt

    port = _port()
    broker = subprocess.Popen(
        ["mosquitto", "-p", str(port)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL
    )
    subscriber = mqtt.Client()
    messages = []
    subscriber.on_message = lambda client, userdata, message: messages.append(
        (message.topic, message.payload.decode(), message.qos, message.retain)
    )
    try:
        deadline = time.monotonic() + 5
        while True:
            try:
                subscriber.connect("127.0.0.1", port, 10)
                break
            except OSError:
                if time.monotonic() >= deadline:
                    raise
                time.sleep(0.05)
        subscriber.subscribe("vibeye/v2/hosts/integration/#", qos=1)
        subscriber.loop_start()
        publisher = Publisher({"host": "127.0.0.1", "port": port}, "integration")
        publisher.publish("snapshot", {"schema": 2, "revision": 1, "sessions": []}, retain=True)
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline and len(messages) < 2:
            time.sleep(0.05)
        topics = {message[0]: message for message in messages}
        assert topics["vibeye/v2/hosts/integration/availability"][2] == 1
        assert topics["vibeye/v2/hosts/integration/snapshot"][2:] == (1, False)
        retained = []
        checker = mqtt.Client()
        checker.on_message = lambda client, userdata, message: retained.append(message.retain)
        checker.connect("127.0.0.1", port, 10)
        checker.subscribe("vibeye/v2/hosts/integration/snapshot", qos=1)
        checker.loop_start()
        deadline = time.monotonic() + 3
        while time.monotonic() < deadline and not retained:
            time.sleep(0.05)
        checker.loop_stop(); checker.disconnect()
        assert retained == [True]
        publisher.client.disconnect(); publisher.client.loop_stop()
    finally:
        subscriber.loop_stop(); subscriber.disconnect()
        broker.terminate(); broker.wait(timeout=5)
