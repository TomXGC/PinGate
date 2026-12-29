"""Independent reader. Only the RFC 6238 public SHA-1 test seed is permitted here."""
from pathlib import Path
import sys
from urllib.parse import parse_qs, urlsplit
from PIL import Image
root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "build" / "reader"))
import zxingcpp

symbol = zxingcpp.read_barcode(Image.open(root / "build" / "rfc-qr.pgm"))
if not symbol:
    raise ValueError("The test image did not decode")
u = urlsplit(symbol.text)
if (u.scheme, u.netloc, u.path) != ("otpauth", "totp", "/PinGate:Windows"):
    raise ValueError("Unexpected account")
if parse_qs(u.query, strict_parsing=True) != {
    "secret": ["GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ"],
    "issuer": ["PinGate"], "algorithm": ["SHA1"], "digits": ["6"], "period": ["30"],
}:
    raise ValueError("Unexpected parameters")
print("ZXing independent QR read passed (public test data only).")
rendered = root / "build" / "preview.png"
if rendered.exists():
    preview = zxingcpp.read_barcode(Image.open(rendered))
    if not preview or preview.text != symbol.text.replace("PinGate:Windows", "PinGate:Test"):
        raise ValueError("Preview dialog QR failed")
    print("Preview dialog QR read passed (public test data only).")
