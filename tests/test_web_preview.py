from pathlib import Path


INDEX = Path(__file__).resolve().parent.parent / "web" / "index.html"


def test_tft_preview_uses_firmware_sized_svg_and_main_pages():
    source = INDEX.read_text(encoding="utf-8")

    assert 'viewBox="0 0 320 240"' in source
    assert "pageTitles={overview:'OVERVIEW',tasks:'TASKS',usage:'USAGE',pet:'PET',device:'DEVICE'}" in source
    assert "['AUTH','waiting_permission']" in source
    assert "progress('5 hour'" in source
    assert "progress('7 day'" in source
    assert "UP/DN pages" in source


def test_tft_preview_marks_unavailable_device_only_values():
    source = INDEX.read_text(encoding="utf-8")

    for label in ("WiFi N/A", "network N/A", "MQTT N/A", "heap N/A", "fb N/A"):
        assert label in source
    assert "petFrame=!petFrame" in source
    assert ",500);" in source
