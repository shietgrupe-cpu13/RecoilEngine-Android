#!/usr/bin/env python3
"""Apply the narrowly scoped libc++ incomplete-type fix to pinned RmlUi."""
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[2]
RMLUI = ROOT / "rts" / "lib" / "RmlUi"
EXPECTED = "2230d1a6e8e0848ed87a5761e2a5160b2a175ba4"
actual = subprocess.check_output(
    ["git", "-C", str(RMLUI), "rev-parse", "HEAD"], text=True
).strip()
if actual != EXPECTED:
    raise SystemExit(f"Unexpected RmlUi revision: {actual} (expected {EXPECTED})")

header_path = RMLUI / "Source" / "Core" / "DataViewDefault.h"
source_path = RMLUI / "Source" / "Core" / "DataViewDefault.cpp"
header = header_path.read_text(encoding="utf-8")
source = source_path.read_text(encoding="utf-8")

header_replacements = (
    (
        "\tDataViewCommon(Element* element, String override_modifier = String(), int sort_offset = 0);\n",
        "\tDataViewCommon(Element* element, String override_modifier = String(), int sort_offset = 0);\n\t~DataViewCommon() override;\n",
    ),
    (
        "\tDataViewText(Element* in_element);\n",
        "\tDataViewText(Element* in_element);\n\t~DataViewText() override;\n",
    ),
)
for old, new in header_replacements:
    if header.count(old) != 1:
        raise SystemExit(f"Expected one exact RmlUi header anchor, found {header.count(old)}")
    header = header.replace(old, new, 1)

include = '#include "DataExpression.h"\n'
namespace = "namespace Rml {\n"
if source.count(include) != 1 or source.index(include) > source.index(namespace):
    raise SystemExit("RmlUi DataExpression include anchor did not match")
if source.count(namespace) < 1 or "DataViewCommon::~DataViewCommon()" in source:
    raise SystemExit("RmlUi source anchor mismatch or patch already applied")
source = source.replace(
    namespace,
    namespace + "\nDataViewCommon::~DataViewCommon() = default;\nDataViewText::~DataViewText() = default;\n",
    1,
)

with header_path.open("w", encoding="utf-8", newline="") as stream:
    stream.write(header)
with source_path.open("w", encoding="utf-8", newline="") as stream:
    stream.write(source)
