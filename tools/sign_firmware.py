"""Furrow OTA signing (ECDSA P-256 over SHA-256 of the application image).

  keygen --out PATH   create a private key at PATH (outside the repo, mode 0600) and write the
                      public key into firmware/app-esp32s3/src/ota_pubkey.h
  sign IMAGE --key PATH   print the 64-byte raw r||s signature as hex (X-Furrow-Signature header)
  verify IMAGE SIGHEX     check a signature against the public key in ota_pubkey.h

Upload: curl -H "Authorization: Bearer $TOKEN" -H "X-Furrow-Signature: $SIG" \
             --data-binary @firmware.bin http://192.168.4.1/ota
"""
import argparse, hashlib, os, re, sys
from pathlib import Path

from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec, utils

ROOT = Path(__file__).resolve().parents[1]
HEADER = ROOT / "firmware/app-esp32s3/src/ota_pubkey.h"


def write_header(pub: ec.EllipticCurvePublicKey) -> None:
    raw = pub.public_bytes(serialization.Encoding.X962, serialization.PublicFormat.UncompressedPoint)
    rows = ",\n    ".join(", ".join(f"0x{b:02x}" for b in raw[i:i + 13]) for i in range(0, 65, 13))
    text = HEADER.read_text()
    text = re.sub(r"static const uint8_t kOtaPublicKey\[65\] = \{[^}]*\};",
                  f"static const uint8_t kOtaPublicKey[65] = {{\n    {rows}}};", text, flags=re.S)
    text = text.replace("kOtaPublicKeyProvisioned = false", "kOtaPublicKeyProvisioned = true")
    HEADER.write_text(text)


def header_key() -> ec.EllipticCurvePublicKey:
    m = re.search(r"kOtaPublicKey\[65\] = \{([^}]*)\}", HEADER.read_text(), re.S)
    raw = bytes(int(x, 16) for x in re.findall(r"0x([0-9a-fA-F]{2})", m.group(1)))
    if len(raw) != 65:
        sys.exit("no public key provisioned in ota_pubkey.h")
    return ec.EllipticCurvePublicKey.from_encoded_point(ec.SECP256R1(), raw)


def main() -> None:
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)
    k = sub.add_parser("keygen"); k.add_argument("--out", required=True)
    s = sub.add_parser("sign"); s.add_argument("image"); s.add_argument("--key", required=True)
    v = sub.add_parser("verify"); v.add_argument("image"); v.add_argument("sig")
    a = ap.parse_args()
    if a.cmd == "keygen":
        out = Path(os.path.expanduser(a.out))
        if ROOT in out.resolve().parents:
            sys.exit("refusing to write a private key inside the repository")
        if out.exists():
            sys.exit(f"{out} exists; not overwriting")
        out.parent.mkdir(parents=True, exist_ok=True)
        key = ec.generate_private_key(ec.SECP256R1())
        pem = key.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8, serialization.NoEncryption())
        fd = os.open(out, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
        os.write(fd, pem); os.close(fd)
        write_header(key.public_key())
        print(f"private key: {out}\npublic key written to {HEADER.relative_to(ROOT)}")
    elif a.cmd == "sign":
        key = serialization.load_pem_private_key(Path(os.path.expanduser(a.key)).read_bytes(), None)
        digest = hashlib.sha256(Path(a.image).read_bytes()).digest()
        der = key.sign(digest, ec.ECDSA(utils.Prehashed(hashes.SHA256())))
        r, s_ = utils.decode_dss_signature(der)
        print(r.to_bytes(32, "big").hex() + s_.to_bytes(32, "big").hex())
    else:
        sig = bytes.fromhex(a.sig)
        der = utils.encode_dss_signature(int.from_bytes(sig[:32], "big"), int.from_bytes(sig[32:], "big"))
        digest = hashlib.sha256(Path(a.image).read_bytes()).digest()
        header_key().verify(der, digest, ec.ECDSA(utils.Prehashed(hashes.SHA256())))
        print("signature OK")


if __name__ == "__main__":
    main()
