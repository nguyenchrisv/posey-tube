import importlib.util
import sys
from pathlib import Path

import pytest


spec = importlib.util.spec_from_file_location(
    "provision", Path(__file__).parents[1] / "scripts" / "provision.py"
)
provision = importlib.util.module_from_spec(spec)
sys.modules[spec.name] = provision
spec.loader.exec_module(provision)


class FakePort:
    def __init__(self, responses):
        self.responses = list(responses)
        self.commands = []

    def write_line(self, command):
        self.commands.append(command)

    def read_line(self, timeout):
        assert timeout > 0
        return self.responses.pop(0)


def secrets():
    return provision.Secrets(
        "CCTW-IoT",
        "wifi secret value",
        "api-token-that-is-long-enough-for-test-123456789",
        "ota-password-long-enough",
    )


def test_provision_protocol_hex_encodes_all_values(capsys):
    port = FakePort(["READY", "OK", "OK", "OK", "OK", "COMMITTED"])
    secret_values = secrets()
    provision.provision(port, secret_values)

    assert port.commands[0] == "POSEY_PROVISION_V1"
    assert port.commands[-1] == "COMMIT"
    assert len(port.commands) == 6
    transcript = "\n".join(port.commands)
    for value in (secret_values.wifi_password, secret_values.api_token,
                  secret_values.ota_password):
        assert value not in transcript
    assert provision.set_command("WIFI_SSID", "A B") == "SET WIFI_SSID 412042"
    assert capsys.readouterr().out == ""


def test_rejects_short_secrets_before_opening_protocol():
    bad = provision.Secrets("CCTW-IoT", "short", "short", "short")
    with pytest.raises(ValueError):
        provision.validate(bad)


def test_device_error_does_not_echo_command_or_secret():
    port = FakePort(["READY", "api-token-that-is-long-enough-for-test-123456789"])
    with pytest.raises(RuntimeError) as excinfo:
        provision.provision(port, secrets())
    assert "unexpected device response" in str(excinfo.value)
    assert secrets().api_token not in str(excinfo.value)


def test_status_query_needs_no_secret_values():
    port = FakePort(["STATUS PROVISIONED"])
    assert provision.query_status(port) == "STATUS PROVISIONED"
    assert port.commands == ["STATUS"]


def test_known_async_logs_do_not_break_provisioning(capsys):
    port = FakePort([
        "HTTP 8090 enabled; waiting for Wi-Fi (secrets are not logged)",
        "READY",
        "mDNS: posey-tube.local; HTTP 8090",
        "OK", "OK", "OK", "OK",
        "posey-tube XIAO ESP32-C6 ready",
        "COMMITTED",
    ])
    provision.provision(port, secrets())
    assert capsys.readouterr().out == ""


def test_main_rejects_invalid_secret_without_opening_serial(capsys, monkeypatch):
    answers = iter([
        "short",
        secrets().api_token, secrets().api_token,
        secrets().ota_password, secrets().ota_password,
    ])
    monkeypatch.setattr(provision.getpass, "getpass", lambda _: next(answers))

    class SerialMustNotOpen:
        def __init__(self, _):
            raise AssertionError("serial must not open for invalid input")

    monkeypatch.setattr(provision, "PosixSerial", SerialMustNotOpen)
    result = provision.main(["--port", "/dev/must-not-open"])
    assert result == 1
    assert "Wi-Fi password must be" in capsys.readouterr().err
