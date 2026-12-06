"""Compile production CLI branches against a deterministic board boundary."""
from pathlib import Path
import sys

source = Path(sys.argv[1]).read_text()


def body(marker):
    start = source.index("{", source.index(marker)) + 1
    depth = 1
    end = start
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    text = source[start:end - 1].rstrip()
    # A branch can end in a preprocessor line that belongs to the next branch.
    while text.splitlines()[-1].lstrip().startswith("#"):
        text = text[:text.rindex("\n")].rstrip()
    return text + "\n"


parts = []
for name in ("cliSkipSpace", "cliIsDefault", "cliFloat"):
    marker = {"cliSkipSpace": "static const char* cliSkipSpace(",
              "cliIsDefault": "static bool cliIsDefault(",
              "cliFloat": "static bool cliFloat("}[name]
    start = source.index(marker)
    signature = source[start:source.index("{", start)]
    parts.append(signature + "{" + body(marker) + "}\n")

for name, marker in (
    ("adc", 'strcmp(config, "adc.multiplier") == 0'),
    ("status", 'strcmp(config, "adc.status") == 0'),
    ("setAdc", 'memcmp(config, "adc.multiplier ", 15) == 0'),
    ("rxDelay", 'memcmp(config, "rxdelay", 7) == 0'),
    ("txDelay", 'memcmp(config, "txdelay", 7) == 0'),
    ("directDelay", 'memcmp(config, "direct.txdelay", 14) == 0'),
    ("regions", 'if (n == 1)'),
):
    parts.append("void Harness::" + name + "(const char *config, char *reply) {"
                 + body(marker) + "}\n")

Path(sys.argv[2]).write_text("\n".join(parts))
