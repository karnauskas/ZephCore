"""Exercise production MAC-only validation with a deterministic HMAC boundary."""
from pathlib import Path
import sys

source = Path(sys.argv[1]).read_text()
parts = []
for name in ("bool Utils::verifyMAC(", "int Utils::MACThenDecrypt(", "bool Utils::constantTimeEqual(", "void Utils::secureZeroize(", "void Utils::toHex("):
    start = source.index(name)
    end = source.index('\n}', start) + 2
    text = source[start:end]
    if name.startswith("int Utils::MACThenDecrypt("):
        brace = text.index("{") + 1
        text = (text[:brace] + "\n\tif (test_mac_then_decrypt) return test_mac_then_decrypt("
                "shared_secret, dest, src, src_len);" + text[brace:])
    parts.append(text)
Path(sys.argv[2]).write_text('static const char hex_chars[] = "0123456789ABCDEF";\n' + '\n'.join(parts))
