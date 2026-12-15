#!/usr/bin/env python3
"""Manual signing only. No package installation, enrollment or module loading."""
import getpass
import hashlib
import json
import os
from pathlib import Path
import resource
import shutil
import subprocess
import sys
import tempfile

NAME = "gb3_ov02c10"
OID = "1.3.6.1.4.1.2312.16.1.2"
ROOT = Path(__file__).resolve().parents[1]
KERNEL = os.uname().release
HEADERS = Path("/lib/modules") / KERNEL / "build"
OUT = Path.home() / ".local/share/gb3-camera" / KERNEL


def check(ok, message):
    if not ok:
        raise ValueError(message)


def run(*args, secret=None):
    return subprocess.run(args, check=True, input=secret, stdout=subprocess.PIPE).stdout


def usb_mounts(devices, usb=False):
    for dev in devices:
        attached = usb or dev.get("tran") == "usb"
        if attached and dev["type"] in ("disk", "part", "crypt"):
            for mount in dev["mountpoints"]:
                if mount and mount.startswith(("/media/", "/run/media/")):
                    yield Path(mount)
        yield from usb_mounts(dev.get("children", []), attached)


def find_usb():
    devices = json.loads(run("lsblk", "-Jpo", "NAME,TRAN,MOUNTPOINTS,TYPE"))
    mounts = set(usb_mounts(devices["blockdevices"]))
    check(len(mounts) == 1, "Exactly one mounted USB volume required under /media or /run/media")
    mount = mounts.pop()
    check(mount.is_mount() and mount.resolve() == mount, "Unexpected mount path")
    check(not ROOT.is_relative_to(mount) and not OUT.resolve().is_relative_to(mount),
          "Extract the project on the laptop, outside the key USB")
    return mount


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def inspect(module, kernel):
    def field(name):
        return run("modinfo", "-F", name, module).decode().strip()
    check(field("name") == NAME and field("version") == "0.3.1", "Unexpected module")
    check(field("vermagic").split()[0] == kernel, "Kernel mismatch")
    check(not field("signer"), "Input is already signed")


def build():
    OUT.mkdir(parents=True, mode=0o700, exist_ok=True)
    with tempfile.TemporaryDirectory(dir="/tmp") as tmp:
        work = Path(tmp)
        for f in ("Makefile", NAME + ".c", "gb3_clock.h", "gb3_regs.h"):
            shutil.copyfile(ROOT / "driver" / f, work / f)
        subprocess.run(["make", "-C", work, "KDIR=" + str(HEADERS)], check=True)
        module = work / (NAME + ".ko")
        inspect(module, KERNEL)
        target = OUT / "unsigned.ko"
        shutil.copyfile(module, target)
        print("Unsigned module SHA256:", digest(target))


def generate(folder, secret):
    folder.mkdir(mode=0o700)
    key, cert = folder / "private.pem", folder / "module.der"
    run("openssl", "genpkey", "-algorithm", "RSA", "-pkeyopt", "rsa_keygen_bits:3072",
        "-aes-256-cbc", "-pass", "stdin", "-out", key, "-quiet", secret=secret)
    check(key.read_bytes().startswith(b"-----BEGIN ENCRYPTED PRIVATE KEY-----"),
          "Expected encrypted PKCS#8")
    run("openssl", "req", "-new", "-x509", "-sha256", "-days", "730",
        "-subj", "/CN=960QFG Camera Module/", "-key", key, "-passin", "stdin",
        "-addext", "basicConstraints=critical,CA:FALSE",
        "-addext", "keyUsage=critical,digitalSignature",
        "-addext", "extendedKeyUsage=codeSigning," + OID,
        "-outform", "DER", "-out", cert, secret=secret)


def sign(folder, secret, source, output, sign_file, expected_hash):
    key, cert = folder / "private.pem", folder / "module.der"
    check(all(f.is_file() and not f.is_symlink() for f in (key, cert)),
          "Incomplete USB key pair")
    check(key.read_bytes().startswith(b"-----BEGIN ENCRYPTED PRIVATE KEY-----"),
          "Encrypted USB key required")
    info = run("openssl", "x509", "-inform", "DER", "-in", cert, "-noout",
               "-ext", "extendedKeyUsage", "-checkend", "0")
    check(OID.encode() in info, "Module-only certificate required")
    public = output / "module.der"
    if public.exists():
        check(public.read_bytes() == cert.read_bytes(), "Local certificate differs")
    with tempfile.TemporaryDirectory(dir=output) as tmp:
        work = Path(tmp)
        pem, sig = work / "public.pem", work / "signature.der"
        data, signed = work / "input.ko", work / "signed.ko"
        shutil.copyfile(source, data)
        check(digest(data) == expected_hash, "Module changed; aborting")
        run("openssl", "x509", "-inform", "DER", "-in", cert, "-out", pem)
        run("openssl", "cms", "-sign", "-binary", "-nocerts", "-noattr",
            "-md", "sha256", "-in", data, "-signer", pem, "-inkey", key,
            "-passin", "stdin", "-outform", "DER", "-out", sig, secret=secret)
        run(sign_file, "-s", sig, "sha256", cert, data, signed)
        raw = signed.read_bytes()
        check(raw.startswith(data.read_bytes() + sig.read_bytes()), "Signature layout mismatch")
        run("openssl", "cms", "-verify", "-binary", "-noverify", "-inform", "DER",
            "-in", sig, "-content", data, "-certfile", pem, "-out", os.devnull)
        check(run("modinfo", "-F", "signer", signed).strip() == b"960QFG Camera Module",
              "Unexpected module signer")
        shutil.copyfile(cert, public)
        signed.replace(output / (NAME + ".ko"))
    print("Signed module verified. Certificate SHA256:", digest(public))
    print("No enrollment or loading performed. Eject the USB safely.")


def main():
    os.umask(0o077)
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    check(os.geteuid() != 0, "Run without sudo")
    check(sys.stdin.isatty(), "Use an interactive terminal")
    if sys.argv[1:] == ["build"]:
        build()
        return
    check(sys.argv[1:] == ["sign"], "Usage: python3 tools/usb-sign.py build|sign")
    source = OUT / "unsigned.ko"
    inspect(source, KERNEL)
    expected_hash = digest(source)
    print("Unsigned module SHA256:", expected_hash)
    mount = find_usb()
    folder = mount / "GB3-module-signing"
    check(not folder.is_symlink(), "Invalid key folder")
    create = not folder.exists()
    check(not create or not (OUT / "module.der").exists(), "Use the original USB")
    print("USB:", mount, "Create encrypted key:" if create else "Reuse key:", folder)
    check(input("Check USB and hash. Type SIGN to proceed: ") == "SIGN", "Cancelled")
    # Keep path lookup on the mounted filesystem even after a lazy unmount.
    os.chdir(mount)
    check(find_usb() == mount and os.path.samefile(".", mount), "USB changed")
    folder = Path(folder.name)
    secret = getpass.getpass("USB key passphrase: ").encode() + b"\n"
    if create:
        check(len(secret) >= 17, "Use at least 16 bytes for the passphrase")
        check(secret == getpass.getpass("Repeat: ").encode() + b"\n", "Mismatch")
        generate(folder, secret)
    sign(folder, secret, source, OUT, HEADERS / "scripts/sign-file", expected_hash)


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, subprocess.CalledProcessError, EOFError, KeyboardInterrupt) as e:
        sys.exit(f"STOP: {e}")
