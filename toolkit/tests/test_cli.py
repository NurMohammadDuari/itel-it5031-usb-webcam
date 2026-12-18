from pathlib import Path
from itel5031_camera.cli import audit

def test_audit_finds_camera_strings(tmp_path: Path):
    p = tmp_path / "blob.bin"
    p.write_bytes(b"xxPC Camera\0SCI USB Camera\0" + b"\x82\x17\x04\x4d")
    out = audit(p)
    assert out["strings"]["PC Camera"] == ["0x2"]
    assert out["camera_pid_bytes"] == ["0x1b"]
