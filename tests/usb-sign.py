"""Use disposable test material in tmpfs. No sudo, MOK or physical USB."""
import importlib.util
import os
from pathlib import Path
import secrets
import sys
import tempfile

spec = importlib.util.spec_from_file_location("signing", Path(__file__).resolve().parents[1] / "tools/usb-sign.py")
m = importlib.util.module_from_spec(spec)
spec.loader.exec_module(m)
os.umask(0o077)
assert list(m.usb_mounts([
    dict(tran="usb", type="disk", mountpoints=[None], children=[
        dict(type="part", mountpoints=["/run/media/user/TEST DRIVE"])]),
    dict(tran="nvme", type="disk", mountpoints=["/media/internal"]),
])) == [Path("/run/media/user/TEST DRIVE")]
with tempfile.TemporaryDirectory(dir="/dev/shm") as tmp:
    m.OUT = Path(tmp)
    m.HEADERS = Path(sys.argv[1]).resolve()
    m.KERNEL = sys.argv[2]
    m.build()
    keydir = m.OUT / "test key"
    password = secrets.token_hex(32).encode() + b"\n"
    m.generate(keydir, password)
    source = m.OUT / "unsigned.ko"
    args = (keydir, password, source, m.OUT, m.HEADERS / "scripts/sign-file")
    try:
        m.sign(*args, "wrong")
    except ValueError as exc:
        assert "Module changed" in str(exc)
    else:
        raise AssertionError("changed module accepted")
    m.sign(*args, m.digest(source))
    assert not list(m.OUT.glob("*.pem"))
    print("PASS USB selection, module change rejection and detached signature verification")
