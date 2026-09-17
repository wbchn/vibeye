import pytest

from vibeye_agent.mqtt_out import Publisher


def test_v2_topics_are_host_scoped(capsys):
    publisher = Publisher({"host": "192.168.1.10"}, "work-mac", dry_run=True)
    publisher.publish("snapshot", {"schema": 2}, retain=True)
    output = capsys.readouterr().out
    assert output.startswith("vibeye/v2/hosts/work-mac/snapshot ")
    assert "vibeye/agents" not in output


def test_rejects_unsafe_host_id_and_anonymous_public_broker():
    with pytest.raises(ValueError):
        Publisher({"host": "192.168.1.10"}, "host/other", dry_run=True)
    with pytest.raises(ValueError):
        Publisher({"host": "broker.emqx.io"}, "host", dry_run=True)
