"""Exercise production MAC-only validation with a deterministic HMAC boundary."""
from pathlib import Path
import sys

source = Path(sys.argv[1]).read_text()
parts = []
for name in ("bool Utils::verifyMAC(", "int Utils::MACThenDecrypt(", "bool Utils::constantTimeEqual(", "void Utils::secureZeroize(", "void Utils::toHex("):
    start = source.index(name)
    end = source.index('\n}', start) + 2
    parts.append(source[start:end])
Path(sys.argv[2]).write_text('static const char hex_chars[] = "0123456789ABCDEF";\n' + '\n'.join(parts))
